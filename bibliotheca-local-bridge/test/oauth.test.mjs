import test from 'node:test';
import assert from 'node:assert/strict';
import { createHash, generateKeyPairSync, randomUUID, sign } from 'node:crypto';
import { mkdtemp, rm, stat } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { LocalStore } from '../src/storage.mjs';
import { verifyIdToken } from '../src/jwt.mjs';
import { login, pkceChallenge, TokenManager, authorizationUrl, ISSUER, TOKEN_URL, JWKS_URL } from '../src/oauth.mjs';

const { publicKey, privateKey } = generateKeyPairSync('rsa', { modulusLength: 2048 });
const jwk = { ...publicKey.export({ format: 'jwk' }), kid: 'test-key', use: 'sig', alg: 'RS256' };
const jwt = ({ audience = 'oaiapp_test123', nonce = 'nonce', subject = 'subject-a', expShift = 3600 } = {}) => {
  const h = Buffer.from(JSON.stringify({ alg: 'RS256', kid: 'test-key', typ: 'JWT' })).toString('base64url');
  const p = Buffer.from(JSON.stringify({ iss: ISSUER, aud: audience, sub: subject, nonce,
    iat: Math.floor(Date.now() / 1000), exp: Math.floor(Date.now() / 1000) + expShift,
    email: 'researcher@example.test' })).toString('base64url');
  const signature = sign('sha256', Buffer.from(`${h}.${p}`), privateKey).toString('base64url');
  return `${h}.${p}.${signature}`;
};
const tokenResponse = (idToken, suffix = '') => ({
  id_token: idToken, access_token: `access${suffix}`, refresh_token: `refresh${suffix}`,
  token_type: 'Bearer', expires_in: 3600,
  scope: 'openid profile email offline_access resource.invoke chatgpt.tokens.use.direct',
});
const getStore = async t => {
  const directory = await mkdtemp(path.join(tmpdir(), 'bibliotheca-oauth-test-'));
  t.after(() => rm(directory, { recursive: true, force: true }));
  return new LocalStore(directory);
};

test('verifies signed ID tokens and rejects tampering, wrong audience/nonce/expiry', () => {
  const options = { keys: [jwk], issuer: ISSUER, audience: 'oaiapp_test123', nonce: 'nonce' };
  assert.equal(verifyIdToken(jwt(), options).subject, 'subject-a');
  assert.throws(() => verifyIdToken(jwt({ nonce: 'other' }), options), /mismatch/);
  assert.throws(() => verifyIdToken(jwt({ audience: 'other' }), options), /mismatch/);
  assert.throws(() => verifyIdToken(jwt({ expShift: -30 }), options), /mismatch/);
  const token = jwt();
  assert.throws(() => verifyIdToken(token.slice(0, -3) + 'xyz', options), /signature/);
});

test('registration URL uses stable host and PKCE, returning sign-in omits secrets', () => {
  assert.equal(pkceChallenge('v'), createHash('sha256').update('v').digest('base64url'));
  const params = { state: 's', nonce: 'n', verifier: 'v', redirectUri: 'http://127.0.0.1:1455/auth/callback',
    hostId: `urn:uuid:${randomUUID()}`, credentials: null };
  const initial = new URL(authorizationUrl(params));
  assert.equal(initial.searchParams.get('client_id'), 'dynamic_agent_client');
  assert.equal(initial.searchParams.get('agent_name_hint'), 'Bibliotheca Patristica');
  assert.equal(initial.searchParams.get('code_challenge_method'), 'S256');
  const returning = new URL(authorizationUrl({ ...params, credentials: {
    clientId: 'oaiapp_test123', idToken: 'secret-id-token', email: 'private@example.test',
  } }));
  assert.equal(returning.searchParams.get('client_id'), 'oaiapp_test123');
  assert.equal(returning.searchParams.has('agent_name_hint'), false);
  assert.ok(!returning.href.includes('secret-id-token'));
  assert.ok(!returning.href.includes('private%40example.test'));
});

test('OAuth loopback callback validates state, exchanges issued client_id and saves 0600 credentials', async t => {
  const store = await getStore(t);
  let authUrl;
  let timesExchanged = 0;
  const loginPromise = login({ store, port: 0, noBrowser: true,
    announce: () => {}, openBrowser: () => {},
    fetchImpl: async (url, opts) => {
      if (url === JWKS_URL) return Response.json({ keys: [jwk] });
      if (url === TOKEN_URL) {
        timesExchanged++;
        const form = new URLSearchParams(opts.body);
        const oauthUrl = new URL(authUrl);
        assert.equal(pkceChallenge(form.get('code_verifier')), oauthUrl.searchParams.get('code_challenge'));
        assert.equal(form.get('client_id'), 'oaiapp_test123');
        assert.equal(form.get('redirect_uri'), oauthUrl.searchParams.get('redirect_uri'));
        return Response.json(tokenResponse(jwt({ audience: 'oaiapp_test123', nonce: oauthUrl.searchParams.get('nonce') })));
      }
      throw new Error(`unexpected request ${url}`);
    },
    openBrowser: url => { authUrl = url; },
    noBrowser: false,
  });
  // login announces and calls openBrowser synchronously after listen.
  while (!authUrl) await new Promise(resolve => setTimeout(resolve, 1));
  const auth = new URL(authUrl);
  const callback = new URL(auth.searchParams.get('redirect_uri'));
  callback.searchParams.set('state', 'wrong-state'); callback.searchParams.set('code', 'abc');
  const invalid = await fetch(callback); assert.equal(invalid.status, 400);
  assert.equal(timesExchanged, 0);
  callback.searchParams.set('state', auth.searchParams.get('state'));
  callback.searchParams.set('client_id', 'oaiapp_test123');
  const good = await fetch(callback);
  assert.equal(good.status, 200);
  const record = await loginPromise;
  assert.equal(record.email, 'researcher@example.test');
  assert.equal(timesExchanged, 1);
  const saved = await store.read();
  assert.equal(saved.credentials.clientId, 'oaiapp_test123');
  assert.ok(saved.hostId.startsWith('urn:uuid:'));
  if (process.platform !== 'win32') assert.equal((await stat(store.filename)).mode & 0o777, 0o600);
});

test('expired token is refreshed only once across concurrent callers', async t => {
  const store = await getStore(t);
  const initial = await store.initialize();
  await store.write({ ...initial, credentials: { clientId: 'oaiapp_test123', subject: 'subject-a',
    accessToken: 'old-access', refreshToken: 'old-refresh', expiresAt: Date.now() - 1000,
    scopes: ['chatgpt.tokens.use.direct'] } });
  let count = 0;
  const manager = new TokenManager({ store, fetchImpl: async (url, options) => {
    assert.equal(url, TOKEN_URL); count++;
    assert.equal(new URLSearchParams(options.body).get('refresh_token'), 'old-refresh');
    await new Promise(resolve => setTimeout(resolve, 20));
    return Response.json({ access_token: 'fresh-access', refresh_token: 'fresh-refresh', expires_in: 3600 });
  } });
  const tokens = await Promise.all(Array.from({ length: 8 }, () => manager.current()));
  assert.deepEqual(tokens, Array(8).fill('fresh-access'));
  assert.equal(count, 1);
  assert.equal((await store.read()).credentials.refreshToken, 'fresh-refresh');
});

test('logout revokes refresh token and retains only nonsecret client identity for reauthorization', async t => {
  const { revokeAndClear, DISCOVERY_URL } = await import('../src/oauth.mjs');
  const store = await getStore(t);
  const state = await store.initialize();
  await store.write({ ...state, credentials: { clientId: 'oaiapp_test123', subject: 'subject-a',
    idToken: 'id-secret', accessToken: 'access-secret', refreshToken: 'refresh-secret',
    scopes: ['chatgpt.tokens.use.direct'], expiresAt: Date.now() + 12000 } });
  const result = await revokeAndClear({ store, fetchImpl: async (url, options) => {
    if (url === DISCOVERY_URL) return Response.json({ revocation_endpoint: 'https://auth.openai.com/api/accounts/oauth/revoke' });
    assert.equal(new URLSearchParams(options.body).get('token'), 'refresh-secret');
    return new Response(null, { status: 200 });
  } });
  assert.equal(result.revoked, true);
  const saved = (await store.read()).credentials;
  assert.equal(saved.clientId, 'oaiapp_test123');
  assert.equal(saved.subject, 'subject-a');
  assert.equal(saved.refreshToken, null);
  assert.equal(saved.accessToken, null);
  assert.equal(saved.idToken, null);
});
