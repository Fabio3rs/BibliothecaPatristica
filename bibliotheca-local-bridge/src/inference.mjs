import { openResponseStream } from './openai.mjs';

export function inferenceTimeouts(env = process.env, overrides = {}) {
  if (!overrides || typeof overrides !== 'object' || Array.isArray(overrides)) throw new Error('Invalid bridge timeouts.');
  const settings = {
    connect: overrides.connect ?? Number(env.BIBLIOTHECA_CONNECT_SECONDS ?? 30),
    idle: overrides.idle ?? Number(env.BIBLIOTHECA_IDLE_SECONDS ?? 120),
    total: overrides.total ?? Number(env.BIBLIOTHECA_TOTAL_SECONDS ?? 900),
    renew: overrides.renew ?? env.BIBLIOTHECA_RENEW_ON_DATA ?? 'false',
  };
  for (const name of ['connect', 'idle', 'total']) {
    if (!Number.isInteger(settings[name]) || settings[name] < 1 || settings[name] > 86400) {
      throw new Error(`Invalid ${name} timeout (1–86400 seconds).`);
    }
  }
  if (settings.renew === 'true') settings.renew = true;
  if (settings.renew === 'false') settings.renew = false;
  if (typeof settings.renew !== 'boolean') throw new Error('Invalid renew option.');
  return settings;
}

export function inferenceDeadline(controller, settings) {
  function timer(name) {
    return setTimeout(() => {
      const message = `Upstream ${name} timeout (${settings[name]}s).`;
      controller.abort(Object.assign(new Error(message), { code: `timeout_${name}` }));
    }, settings[name] * 1000);
  }
  let total = timer('total');
  const connect = timer('connect');
  let idle;
  return {
    connected() {
      clearTimeout(connect);
      idle = timer('idle');
    },
    received() {
      clearTimeout(idle);
      idle = timer('idle');
      if (settings.renew) {
        clearTimeout(total);
        total = timer('total');
      }
    },
    close() {
      clearTimeout(connect);
      clearTimeout(idle);
      clearTimeout(total);
    },
  };
}

// Observe upstream activity before conversion, including non-streaming Chat requests.
export async function withInference({ controller = new AbortController(), timeouts = inferenceTimeouts(), ...request }, consume) {
  const deadline = inferenceDeadline(controller, timeouts);
  const { signal } = controller;
  try {
    const response = await openResponseStream({ ...request, signal });
    deadline.connected();
    if (!response.body) throw new Error('OpenAI did not return a response body.');
    const body = response.body.pipeThrough(new TransformStream({
      transform(chunk, output) {
        if (chunk.byteLength) deadline.received();
        output.enqueue(chunk);
      },
    }), { signal });
    const result = await consume(new Response(body, { status: response.status, headers: response.headers }));
    signal.throwIfAborted();
    return result;
  } catch (error) {
    throw signal.aborted ? signal.reason : error;
  } finally {
    deadline.close();
  }
}
