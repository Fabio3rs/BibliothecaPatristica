import test from 'node:test';
import assert from 'node:assert/strict';
import { createServer as createHttpServer } from 'node:http';
import { createBridgeServer, PUBLIC_ORIGIN } from '../src/proxy.mjs';
import { printResponseStream, validateRequest } from '../src/openai.mjs';

async function getPort() {
  const s = createHttpServer();
  await new Promise(resolve => s.listen(0, '127.0.0.1', resolve));
  const port = s.address().port;
  await new Promise(resolve => s.close(resolve));
  return port;
}
async function bridge(t, fetchImpl) {
  const port = await getPort();
  const manager = { current: async () => 'fake-local-token' };
  const b = createBridgeServer({ manager, port, pairingToken: 'pair-secret', fetchImpl });
  await b.listen();
  t.after(() => b.close());
  return { port, url: `http://127.0.0.1:${port}` };
}
const authHeaders = { Origin: PUBLIC_ORIGIN, Authorization: 'Bearer pair-secret' };

test('CORS preflight only permits the exact GitHub Pages origin', async t => {
  const b = await bridge(t, async () => Response.json({ models: [] }));
  const target = `${b.url}/api/models`;
  const ok = await fetch(target, { method: 'OPTIONS', headers: {
    Origin: PUBLIC_ORIGIN, 'Access-Control-Request-Headers': 'authorization',
    'Access-Control-Request-Private-Network': 'true',
  } });
  assert.equal(ok.status, 204);
  assert.equal(ok.headers.get('Access-Control-Allow-Origin'), PUBLIC_ORIGIN);
  assert.equal(ok.headers.get('Access-Control-Allow-Private-Network'), 'true');
  const evil = await fetch(target, { method: 'OPTIONS', headers: { Origin: 'https://evil.example' } });
  assert.equal(evil.status, 403);
  assert.equal(evil.headers.get('Access-Control-Allow-Origin'), null);
});

test('pairing, exact Origin and methods protect local requests', async t => {
  let upstreamCalls = 0;
  const b = await bridge(t, async () => { upstreamCalls++; return Response.json({ models: [] }); });
  const missing = await fetch(`${b.url}/api/models`, { headers: { Origin: PUBLIC_ORIGIN } });
  assert.equal(missing.status, 401);
  const evil = await fetch(`${b.url}/api/models`, { headers: { ...authHeaders, Origin: 'https://evil.example' } });
  assert.equal(evil.status, 403);
  const health = await fetch(`${b.url}/health`); assert.equal(health.status, 200);
  const wrongMethod = await fetch(`${b.url}/api/responses`, { headers: authHeaders });
  assert.equal(wrongMethod.status, 405);
  assert.equal(upstreamCalls, 0);
  const host = await new Promise((resolve, reject) => {
    // Use a raw HTTP request to override Host.
    import('node:http').then(({ request }) => {
      const outgoing = request({ host: '127.0.0.1', port: b.port, path: '/health', headers: { Host: 'evil.example' } }, res => {
        res.resume(); res.on('end', () => resolve(res.statusCode));
      }); outgoing.on('error', reject); outgoing.end();
    }).catch(reject);
  });
  assert.equal(host, 403);
});

test('proxy restricts models and streams Responses without forwarding OAuth token to browser', async t => {
  let saw = 0;
  const b = await bridge(t, async (url, options) => {
    saw++;
    assert.equal(options.headers.Authorization, 'Bearer fake-local-token');
    if (url.endsWith('/models')) return Response.json({ models: [
      { slug: 'gpt-6.1-sol', display_name: 'GPT 6.1 Sol', visibility: 'list' },
      { slug: 'hidden', visibility: 'hidden' },
    ] });
    const body = JSON.parse(options.body);
    assert.equal(body.store, false); assert.equal(body.stream, true);
    assert.equal(body.model, 'gpt-6.1-sol');
    assert.ok(body.instructions.includes('Bibliotheca Patristica'));
    assert.equal(body.tools[0].name, 'bibliotheca');
    return new Response('data: {"type":"response.output_text.delta","delta":"Olá"}\n\ndata: {"type":"response.completed"}\n\n', {
      status: 200, headers: { 'content-type': 'text/event-stream' },
    });
  });
  const models = await fetch(`${b.url}/api/models`, { headers: authHeaders });
  assert.deepEqual((await models.json()).models, [{ slug: 'gpt-6.1-sol', displayName: 'GPT 6.1 Sol' }]);
  const response = await fetch(`${b.url}/api/responses`, { method: 'POST', headers: {
    ...authHeaders, 'Content-Type': 'application/json',
  }, body: JSON.stringify({ model: 'gpt-6.1-sol', input: [{ role: 'user', content: 'Explique Agostinho' }],
    tools: [{ type: 'namespace', name: 'bibliotheca', description: 'Search corpus', tools: [{
      type: 'function', name: 'search_corpus', description: 'Search summaries',
      parameters: { type: 'object', properties: { query: { type: 'string' } } },
    }] }],
  }) });
  assert.equal(response.status, 200);
  assert.equal(response.headers.get('content-type'), 'text/event-stream; charset=utf-8');
  const text = await response.text(); assert.match(text, /Olá/);
  assert.equal(text.includes('fake-local-token'), false);
  assert.equal(saw, 2);
});

test('rejects unrelated tools and unsupported Responses parameters', () => {
  assert.throws(() => validateRequest({ model: 'gpt-6.1-sol', input: [{ role: 'user', content: 'hi' }], store: true }), /Unsupported/);
  assert.throws(() => validateRequest({ model: 'gpt-6.1-sol', input: [{ role: 'user', content: 'hi' }], tools: [
    { type: 'mcp', server_label: 'generic', server_url: 'https://x' },
  ] }), /Only the Bibliotheca/);
  assert.throws(() => validateRequest({ model: 'gpt-6.1-sol', input: [{ role: 'user', content: 'hi' }], tools: [
    { type: 'namespace', name: 'bibliotheca', tools: [{ type: 'function', name: 'exec_shell' }] },
  ] }), /Invalid Bibliotheca/);
  const req = validateRequest({ model: 'gpt-6.1-sol', input: [{ role: 'user', content: 'hi' }] });
  assert.equal(req.store, false); assert.equal(req.stream, true);
});

test('CLI SSE parser only succeeds when response.completed arrives', async () => {
  const chunks = [];
  await printResponseStream(new Response('data: {"type":"response.output_text.delta","delta":"OK"}\r\n\r\ndata: {"type":"response.completed"}\r\n\r\n'), {
    write(text) { chunks.push(text); },
  });
  assert.equal(chunks.join(''), 'OK\n');
  await assert.rejects(printResponseStream(new Response('data: {"type":"response.failed","response":{"error":{"code":"subscription_sharing_usage_limit_exceeded"}}}\n\n'), {
    write() {},
  }), /subscription_sharing_usage_limit_exceeded/);
});
