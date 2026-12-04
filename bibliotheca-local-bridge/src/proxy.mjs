import { createServer } from 'node:http';
import { randomBytes } from 'node:crypto';
import { constantTimeEqual } from './jwt.mjs';
import { listModels, openResponseStream } from './openai.mjs';
import { LocalReasoningStore, chatToResponses, chatFrames, chatJson, sseChunk, sseError } from './chat-compat.mjs';

export const PUBLIC_ORIGIN = 'https://fabio3rs.github.io';
const headersBase = {
  'Cache-Control': 'no-store',
  'Referrer-Policy': 'no-referrer',
  'X-Content-Type-Options': 'nosniff',
};
function json(res, status, data) {
  res.writeHead(status, { ...headersBase, 'Content-Type': 'application/json; charset=utf-8' });
  res.end(JSON.stringify(data));
}
async function jsonBody(req) {
  if (req.headers['content-type']?.split(';')[0].trim() !== 'application/json') throw new Error('Content-Type must be application/json.');
  let length = 0; const parts = [];
  for await (const chunk of req) {
    length += chunk.length;
    if (length > 200_000) throw new Error('Request exceeds 200 KB.');
    parts.push(chunk);
  }
  try { return JSON.parse(Buffer.concat(parts).toString('utf8')); }
  catch { throw new Error('Invalid JSON.'); }
}

export function createBridgeServer({ manager, fetchImpl = fetch, port = 1456,
  pairingToken = randomBytes(32).toString('base64url') } = {}) {
  if (!manager) throw new Error('Token manager is required.');
  const serverOrigin = `http://127.0.0.1:${port}`;
  let active = 0;
  const reasoningStore = new LocalReasoningStore();
  const server = createServer(async (req, res) => {
    if (req.headers.host !== `127.0.0.1:${port}`) return json(res, 403, { error: 'Invalid Host header.' });
    const origin = req.headers.origin;
    const allowedOrigin = origin === PUBLIC_ORIGIN || origin === serverOrigin;
    if (origin && !allowedOrigin) return json(res, 403, { error: 'Origin denied.' });
    if (origin && allowedOrigin) {
      res.setHeader('Access-Control-Allow-Origin', origin);
      res.setHeader('Vary', 'Origin');
    }
    if (req.method === 'OPTIONS') {
      if (!allowedOrigin) return json(res, 403, { error: 'Origin denied.' });
      res.writeHead(204, {
        ...headersBase,
        'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
        'Access-Control-Allow-Headers': 'Content-Type, Authorization',
        'Access-Control-Max-Age': '600',
        ...(req.headers['access-control-request-private-network'] === 'true'
          ? { 'Access-Control-Allow-Private-Network': 'true' } : {}),
      });
      res.end(); return;
    }
    const url = new URL(req.url || '/', serverOrigin);
    if (url.pathname === '/health' && req.method === 'GET') {
      json(res, 200, { ok: true, name: 'Bibliotheca Patristica local bridge', authenticated: false }); return;
    }
    if (!['/api/models', '/api/responses', '/v1/models', '/v1/chat/completions'].includes(url.pathname)) {
      json(res, 404, { error: 'Not found.' }); return;
    }
    const auth = typeof req.headers.authorization === 'string'
      ? /^Bearer ([^\s]{1,256})$/i.exec(req.headers.authorization) : null;
    if (!auth || !constantTimeEqual(auth[1], pairingToken)) {
      json(res, 401, { error: 'Pairing token missing or invalid.' }); return;
    }
    if (active >= 2) return json(res, 429, { error: 'Concurrent request limit reached.' });
    active++;
    try {
      if (['/api/models', '/v1/models'].includes(url.pathname) && req.method === 'GET') {
        const models = await listModels({ manager, fetchImpl });
        json(res, 200, url.pathname === '/v1/models'
          ? { object: 'list', data: models.map(m => ({ id: m.slug, object: 'model', name: m.displayName })) }
          : { models });
        return;
      }
      if (!['/api/responses', '/v1/chat/completions'].includes(url.pathname) || req.method !== 'POST') {
        json(res, 405, { error: 'Method not allowed.' }); return;
      }
      const payload = await jsonBody(req);
      const isChat = url.pathname === '/v1/chat/completions';
      const conversion = isChat ? chatToResponses(payload, reasoningStore) : null;
      const ac = new AbortController();
      const deadline = setTimeout(() => ac.abort(new Error('Upstream request timed out')), 120000);
      res.on('close', () => { if (!res.writableEnded) ac.abort(new Error('Client disconnected')); });
      try {
        const upstream = await openResponseStream({ manager, fetchImpl, body: conversion?.responseBody || payload, signal: ac.signal });
        if (!upstream.ok) {
          const details = await upstream.json().catch(() => ({}));
          json(res, upstream.status, {
            error: details?.error?.code || 'openai_request_failed',
            message: typeof details?.error?.message === 'string' ? details.error.message.slice(0, 400) : 'OpenAI request failed.'
          });
          return;
        }
        if (!upstream.body) {
          console.error('[bridge]', upstream);
          throw new Error('OpenAI did not return an SSE response.');
        }
        if (isChat && !conversion.stream) {
          json(res, 200, await chatJson(upstream, { model: conversion.model, store: reasoningStore }));
          return;
        }
        res.writeHead(200, {
          ...headersBase, 'Content-Type': 'text/event-stream; charset=utf-8',
          'X-Accel-Buffering': 'no'
        });
        const writable = async chunk => {
          if (!res.write(chunk)) await new Promise(resolve => {
            const done = () => { res.off('drain', done); res.off('close', done); resolve(); };
            res.once('drain', done); res.once('close', done);
          });
        };
        if (isChat) {
          try {
            for await (const chunk of chatFrames(upstream, { model: conversion.model, store: reasoningStore })) {
              if (ac.signal.aborted) break;
              await writable(sseChunk(chunk));
            }
          } catch (error) {
            if (!ac.signal.aborted && !res.destroyed) await writable(sseError(error));
          }
          if (!res.destroyed) res.end('data: [DONE]\n\n');
        } else {
          for await (const chunk of upstream.body) {
            if (ac.signal.aborted) break;
            await writable(chunk);
          }
          res.end();
        }
      } finally { clearTimeout(deadline); }
    } catch (error) {
      if (!res.headersSent) {
        const isValidation = /Invalid|Unsupported|must be|Body|Input|Only the Bibliotheca|exceeds|definition/i.test(error.message);
        json(res, isValidation ? 400 : 502, { error: isValidation ? 'bad_request' : 'bridge_error', message: String(error.message).slice(0, 300) });
      } else res.destroy();
    } finally { active--; }
  });
  return {
    server, pairingToken, port, listen: () => new Promise((resolve, reject) => {
      server.once('error', reject);
      server.listen(port, '127.0.0.1', resolve);
    }), close: () => new Promise((resolve, reject) => server.close(e => e ? reject(e) : resolve()))
  };
}
