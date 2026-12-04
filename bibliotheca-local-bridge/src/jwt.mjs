import { createPublicKey, verify, timingSafeEqual, createHash } from 'node:crypto';

const decodeJson = part => {
  const decoded = Buffer.from(part, 'base64url').toString('utf8');
  return JSON.parse(decoded);
};
export function constantTimeEqual(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string') return false;
  const left = Buffer.from(a); const right = Buffer.from(b);
  return left.length === right.length && timingSafeEqual(left, right);
}

// Deliberately allow only known asymmetric algorithms, never JWT "none" or HS256.
export function verifyIdToken(token, { keys, issuer, audience, nonce, expectedSubject, accessToken, now = Date.now() }) {
  if (typeof token !== 'string' || token.length > 32768) throw new Error('Invalid ID token.');
  const parts = token.split('.');
  if (parts.length !== 3) throw new Error('Malformed ID token.');
  const [encodedHeader, encodedClaims, encodedSig] = parts;
  let header, claims;
  try { header = decodeJson(encodedHeader); claims = decodeJson(encodedClaims); }
  catch { throw new Error('Invalid ID token encoding.'); }
  if (!['RS256', 'ES256'].includes(header.alg) || typeof header.kid !== 'string') {
    throw new Error('Unsupported ID token signature algorithm.');
  }
  const jwk = keys.find(k => k.kid === header.kid && (k.use === undefined || k.use === 'sig') &&
    (k.alg === undefined || k.alg === header.alg) &&
    (header.alg === 'RS256' ? k.kty === 'RSA' : k.kty === 'EC' && k.crv === 'P-256'));
  if (!jwk) throw new Error('ID token signing key not found.');
  const key = createPublicKey({ key: jwk, format: 'jwk' });
  const signature = Buffer.from(encodedSig, 'base64url');
  const authentic = verify('sha256', Buffer.from(`${encodedHeader}.${encodedClaims}`),
    header.alg === 'ES256' ? { key, dsaEncoding: 'ieee-p1363' } : key, signature);
  if (!authentic) throw new Error('Invalid ID token signature.');
  if (claims.at_hash !== undefined) {
    const expected = typeof accessToken === 'string' ? createHash('sha256')
      .update(accessToken).digest().subarray(0, 16).toString('base64url') : '';
    if (!constantTimeEqual(claims.at_hash, expected)) throw new Error('ID token access-token hash mismatch.');
  }
  const nowSeconds = Math.floor(now / 1000);
  if (claims.iss !== issuer ||
    !(typeof claims.aud === 'string' ? claims.aud === audience : Array.isArray(claims.aud) && claims.aud.includes(audience)) ||
    !Number.isInteger(claims.exp) || claims.exp <= nowSeconds - 5 ||
    !Number.isInteger(claims.iat) || claims.iat > nowSeconds + 5 ||
    (claims.nbf != null && (!Number.isInteger(claims.nbf) || claims.nbf > nowSeconds + 5)) ||
    (Array.isArray(claims.aud) && claims.aud.length > 1 && claims.azp !== audience) ||
    !constantTimeEqual(claims.nonce, nonce) ||
    typeof claims.sub !== 'string' || !claims.sub ||
    (expectedSubject && claims.sub !== expectedSubject)) {
    throw new Error('ID token identity/nonce/timestamp mismatch.');
  }
  return {
    subject: claims.sub, email: typeof claims.email === 'string' ? claims.email : '',
    name: typeof claims.name === 'string' ? claims.name : '', issuer: claims.iss
  };
}
