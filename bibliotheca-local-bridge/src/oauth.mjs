import { createHash, randomBytes } from 'node:crypto';
import { createServer } from 'node:http';
import { spawn } from 'node:child_process';
import { constantTimeEqual, verifyIdToken } from './jwt.mjs';

export const RESOURCE = 'https://api.openai.com/v1';
export const ISSUER = 'https://auth.openai.com';
export const AUTHORIZE_URL = `${ISSUER}/api/accounts/authorize`;
export const TOKEN_URL = `${ISSUER}/api/accounts/oauth/token`;
export const JWKS_URL = `${ISSUER}/.well-known/jwks.json`;
export const DISCOVERY_URL = `${ISSUER}/.well-known/openid-configuration`;
export const SCOPE = 'openid profile email offline_access resource.invoke chatgpt.tokens.use.direct';
const random = n => randomBytes(n).toString('base64url');
export const pkceChallenge = verifier => createHash('sha256').update(verifier).digest('base64url');

async function boundedJson(response, limit = 128 * 1024) {
  const reader = response.body?.getReader();
  if (!reader) throw new Error('Empty response.');
  const chunks = []; let size = 0;
  try {
    for (; ;) {
      const { value, done } = await reader.read();
      if (done) break;
      size += value.byteLength;
      if (size > limit) throw new Error('OAuth response exceeded limit.');
      chunks.push(value);
    }
  } finally { reader.releaseLock(); }
  return JSON.parse(Buffer.concat(chunks, size).toString('utf8'));
}

export async function postToken(form, { fetchImpl = fetch } = {}) {
  const response = await fetchImpl(TOKEN_URL, {
    method: 'POST', redirect: 'error', signal: AbortSignal.timeout(25000),
    headers: { 'Content-Type': 'application/x-www-form-urlencoded', Accept: 'application/json' },
    body: new URLSearchParams(form),
  });
  const json = await boundedJson(response).catch(() => ({}));
  if (!response.ok) {
    const err = new Error(`OAuth token request failed: ${json.error || response.status}`);
    err.code = typeof json.error === 'string' ? json.error : 'oauth_error';
    throw err;
  }
  return json;
}
export async function getSigningKeys({ fetchImpl = fetch } = {}) {
  // Official OpenAI JWKS; not fetched from untrusted user input.
  const response = await fetchImpl(JWKS_URL, { redirect: 'error', signal: AbortSignal.timeout(25000) });
  if (!response.ok) throw new Error(`OpenAI JWKS HTTP ${response.status}`);
  const json = await boundedJson(response);
  if (!Array.isArray(json.keys) || json.keys.length > 100) throw new Error('Invalid OpenAI JWKS.');
  return json.keys;
}
export async function processOAuthTokens({ tokens, clientId, nonce, oldCredentials = null, store,
  fetchImpl = fetch }) {
  if (typeof tokens.id_token !== 'string' || typeof tokens.access_token !== 'string' ||
    typeof tokens.refresh_token !== 'string' || tokens.token_type?.toLowerCase() !== 'bearer') {
    throw new Error('OAuth did not return the required ChatGPT plan credentials.');
  }
  const identity = verifyIdToken(tokens.id_token, {
    keys: await getSigningKeys({ fetchImpl }), issuer: ISSUER, audience: clientId, nonce,
    expectedSubject: oldCredentials?.subject, accessToken: tokens.access_token,
  });
  if (tokens.client_id && tokens.client_id !== clientId) throw new Error('OAuth response client ID mismatch.');
  const scopes = String(tokens.scope || '').split(/\s+/).filter(Boolean);
  const expiresIn = Number(tokens.expires_in);
  if (!Number.isFinite(expiresIn) || expiresIn <= 0) throw new Error('Invalid access token expiry.');
  const state = await store.initialize();
  if (oldCredentials && oldCredentials.clientId !== clientId) throw new Error('Client changed during reauthorization.');
  const record = {
    clientId, subject: identity.subject, email: identity.email, name: identity.name,
    idToken: tokens.id_token, accessToken: tokens.access_token, refreshToken: tokens.refresh_token,
    scopes, expiresAt: Date.now() + Math.min(expiresIn, 86400) * 1000,
    savedAt: new Date().toISOString(),
  };
  await store.write({ ...state, credentials: record });
  return record;
}
export function authorizationUrl({ state, nonce, verifier, redirectUri, hostId, credentials, newClient = false }) {
  const initial = newClient || !credentials?.clientId;
  const query = new URLSearchParams({
    client_id: initial ? 'dynamic_agent_client' : credentials.clientId,
    ext_agent_host_id: hostId,
    response_type: 'code', redirect_uri: redirectUri,
    scope: SCOPE, resource: RESOURCE, state, nonce,
    code_challenge_method: 'S256', code_challenge: pkceChallenge(verifier),
  });
  if (initial) query.set('agent_name_hint', 'Bibliotheca Patristica');
  else {
    // Returning account: show OpenAI's account picker. Avoid placing ID tokens
    // or email in a URL printed to the terminal (hints are optional).
  }
  return `${AUTHORIZE_URL}?${query}`;
}

export function openSystemBrowser(url) {
  const plat = process.platform;
  const cmd = plat === 'win32' ? 'cmd' : plat === 'darwin' ? 'open' : 'xdg-open';
  const args = plat === 'win32' ? ['/c', 'start', '', url] : [url];
  try {
    const child = spawn(cmd, args, { stdio: 'ignore', detached: true, windowsHide: true });
    child.on('error', () => { });
    child.unref();
  } catch { /* Terminal URL fallback shown by caller. */ }
}

export async function login({ store, noBrowser = false, newClient = false, port = 1455,
  fetchImpl = fetch, announce = console.log, openBrowser = openSystemBrowser }) {
  const stateRecord = await store.initialize();
  const original = newClient ? null : stateRecord.credentials;
  const verifier = random(48), state = random(32), nonce = random(32);
  let redirectUri;
  let resolveResult, rejectResult;
  const completed = new Promise((resolve, reject) => { resolveResult = resolve; rejectResult = reject; });
  let used = false;
  const server = createServer(async (req, res) => {
    const livePort = server.address()?.port;
    const received = new URL(req.url || '/', `http://127.0.0.1:${livePort}`);
    if (req.method !== 'GET' || received.pathname !== '/auth/callback' || req.headers.host !== `127.0.0.1:${livePort}`) {
      res.writeHead(404); res.end('Not found'); return;
    }
    res.setHeader('Referrer-Policy', 'no-referrer');
    res.setHeader('Cache-Control', 'no-store');
    res.setHeader('Content-Security-Policy', "default-src 'none'; style-src 'unsafe-inline'");
    res.setHeader('X-Content-Type-Options', 'nosniff');
    if (used || !constantTimeEqual(received.searchParams.get('state'), state)) {
      res.writeHead(400); res.end('Invalid or already consumed OAuth state.'); return;
    }
    used = true;
    try {
      if (received.searchParams.has('error')) throw new Error(`Authorization rejected: ${received.searchParams.get('error')}`);
      const code = received.searchParams.get('code');
      if (!code) throw new Error('OAuth callback did not contain a code.');
      const fromCallback = received.searchParams.get('client_id');
      const clientId = original?.clientId || fromCallback;
      if (!clientId || clientId === 'dynamic_agent_client' ||
        (original && fromCallback && fromCallback !== original.clientId)) {
        throw new Error('Dynamic registration did not provide a valid client ID.');
      }
      const tokens = await postToken({
        grant_type: 'authorization_code', client_id: clientId, code, code_verifier: verifier,
        redirect_uri: redirectUri, resource: RESOURCE,
      }, { fetchImpl });
      const record = await processOAuthTokens({
        tokens, clientId, nonce,
        oldCredentials: original, store, fetchImpl
      });
      res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
      res.end('<!doctype html><meta charset="utf-8"><title>Bibliotheca</title><h2>Autorização concluída.</h2><p>Volte ao terminal. Você pode fechar esta aba.</p>');
      resolveResult(record);
    } catch (error) {
      res.writeHead(400, { 'Content-Type': 'text/html; charset=utf-8' });
      res.end('<!doctype html><meta charset="utf-8"><title>Bibliotheca</title><h2>Não foi possível autorizar.</h2><p>Confira a mensagem no terminal.</p>');
      rejectResult(error);
    }
  });
  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(port, '127.0.0.1', resolve);
  });
  port = server.address().port;
  redirectUri = `http://127.0.0.1:${port}/auth/callback`;
  const url = authorizationUrl({
    state, nonce, verifier, redirectUri, hostId: stateRecord.hostId,
    credentials: original, newClient
  });
  announce(`Abra o endereço oficial para autorizar:\n${url}\n`);
  if (!noBrowser) openBrowser(url);
  const timeout = setTimeout(() => rejectResult(new Error('OAuth callback timed out (5 minutes).')), 300000);
  try { return await completed; }
  finally { clearTimeout(timeout); await new Promise(resolve => server.close(resolve)); }
}

export class TokenManager {
  constructor({ store, fetchImpl = fetch }) { this.store = store; this.fetchImpl = fetchImpl; this.pending = null; }
  async current() {
    const state = await this.store.initialize();
    const credentials = state.credentials;
    if (!credentials?.accessToken || !credentials?.refreshToken) throw new Error('Not signed in: run node src/cli.mjs login.');
    if (!credentials.scopes?.includes('chatgpt.tokens.use.direct')) {
      throw new Error('ChatGPT plan usage was not granted. Reauthorize in ChatGPT settings.');
    }
    if (Date.now() < credentials.expiresAt - 60000) return credentials.accessToken;
    if (!this.pending) {
      this.pending = this.refresh(credentials).finally(() => { this.pending = null; });
    }
    return this.pending;
  }
  async refresh(old) {
    // Within this process all requesters share a single rotation. Do not run
    // multiple copies of the bridge concurrently against the same credential file.
    let tokens;
    try {
      tokens = await postToken({
        grant_type: 'refresh_token', client_id: old.clientId, refresh_token: old.refreshToken,
        resource: RESOURCE,
      }, { fetchImpl: this.fetchImpl });
    } catch (error) {
      if (['invalid_grant', 'invalid_refresh_token', 'refresh_token_expired',
        'refresh_token_invalidated', 'refresh_token_reused', 'token_expired'].includes(error.code)) {
        const saved = await this.store.read();
        if (saved?.credentials?.refreshToken === old.refreshToken) await this.store.write({
          ...saved, credentials: {
            ...saved.credentials, accessToken: null, refreshToken: null,
            idToken: null, scopes: [], expiresAt: 0
          },
        });
        throw new Error('ChatGPT session expired or revoked. Run login again.');
      }
      throw error;
    }
    if (typeof tokens.access_token !== 'string' || typeof tokens.refresh_token !== 'string' ||
      !Number.isFinite(Number(tokens.expires_in)) || Number(tokens.expires_in) < 1) {
      throw new Error('Refresh response missing rotating credentials.');
    }
    const record = {
      ...old, accessToken: tokens.access_token, refreshToken: tokens.refresh_token,
      expiresAt: Date.now() + Number(tokens.expires_in) * 1000,
      scopes: tokens.scope ? String(tokens.scope).split(/\s+/).filter(Boolean) : old.scopes,
      savedAt: new Date().toISOString(),
    };
    const state = await this.store.read();
    if (!state?.credentials || state.credentials.clientId !== old.clientId ||
      state.credentials.refreshToken !== old.refreshToken) throw new Error('Credentials changed during refresh.');
    await this.store.write({ ...state, credentials: record });
    return record.accessToken;
  }
}

export async function revokeAndClear({ store, fetchImpl = fetch }) {
  const state = await store.initialize();
  const old = state.credentials;
  if (!old?.refreshToken) return { revoked: true };
  let revoked = false;
  try {
    const discoveryResponse = await fetchImpl(DISCOVERY_URL, { redirect: 'error', signal: AbortSignal.timeout(25000) });
    if (!discoveryResponse.ok) throw new Error('OIDC discovery unavailable.');
    const config = await boundedJson(discoveryResponse);
    const endpoint = new URL(config.revocation_endpoint);
    if (endpoint.protocol !== 'https:' || endpoint.hostname !== 'auth.openai.com') throw new Error('Invalid revocation endpoint.');
    const res = await fetchImpl(endpoint, {
      method: 'POST', redirect: 'error', signal: AbortSignal.timeout(25000),
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: new URLSearchParams({ token: old.refreshToken, token_type_hint: 'refresh_token', client_id: old.clientId })
    });
    revoked = res.ok;
  } catch { revoked = false; }
  // Retain the issued client/account identity for later OAuth reauthorization,
  // but remove every bearer credential from persistent storage.
  await store.write({
    ...state, credentials: {
      ...old, accessToken: null, refreshToken: null,
      idToken: null, scopes: [], expiresAt: 0
    }
  });
  return { revoked };
}
