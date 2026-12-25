import test from 'node:test';
import assert from 'node:assert/strict';
import { createServer as createHttpServer } from 'node:http';
import { createBridgeServer, PUBLIC_ORIGIN } from '../src/proxy.mjs';
import { chatToResponses, LocalReasoningStore } from '../src/chat-compat.mjs';

const key = 'test-only-local-secret';
const headers = { Origin: PUBLIC_ORIGIN, Authorization: `Bearer ${key}` };
function sse(...events) {
  return new Response(events.map(e => `data: ${JSON.stringify(e)}\n\n`).join(''),
    { status: 200, headers: { 'Content-Type': 'text/event-stream' } });
}
async function bridge(t, upstreamFetch) {
  const stub = createHttpServer();
  await new Promise(resolve => stub.listen(0, '127.0.0.1', resolve));
  const port = stub.address().port;
  await new Promise(resolve => stub.close(resolve));
  const b = createBridgeServer({ manager: { current: async () => 'fake-oauth-token' },
    port, pairingToken: key, fetchImpl: upstreamFetch });
  await b.listen(); t.after(() => b.close());
  return `http://127.0.0.1:${port}`;
}
const chatTool = { type: 'function', function: { name: 'search_corpus', description: 'Search the corpus',
  parameters: { type: 'object', properties: { query: { type: 'string' } }, required: ['query'] } } };
const body = (messages, stream = true, tools = [chatTool]) => ({
  model: 'gpt-test', messages, tools, tool_choice: 'auto', reasoning_effort: 'none',
  temperature: 0, stream, stream_options: { include_usage: true },
});
const post = (url, payload, extraHeaders = headers) => fetch(`${url}/v1/chat/completions`, {
  method: 'POST', headers: { ...extraHeaders, 'Content-Type': 'application/json' }, body: JSON.stringify(payload),
});

test('AgentChat settings use local Bearer key, with explicit CORS preflight', async t => {
  const url = await bridge(t, async input => {
    if (input.endsWith('/models')) return Response.json({ models: [{ slug: 'gpt-test', display_name: 'GPT Test', visibility: 'list' }] });
    throw new Error(`Unexpected call ${input}`);
  });
  const opt = await fetch(`${url}/v1/models`, { method: 'OPTIONS', headers: {
    Origin: PUBLIC_ORIGIN, 'Access-Control-Request-Method': 'GET',
    'Access-Control-Request-Headers': 'authorization',
  } });
  assert.equal(opt.status, 204);
  assert.match(opt.headers.get('access-control-allow-headers'), /authorization/i);
  assert.equal((await fetch(`${url}/v1/models`, { headers: { Origin: PUBLIC_ORIGIN } })).status, 401);
  assert.equal((await fetch(`${url}/v1/models`, { headers: {
    Origin: PUBLIC_ORIGIN, Authorization: 'Bearer wrong',
  } })).status, 401);
  const models = await fetch(`${url}/v1/models`, { headers });
  assert.equal(models.status, 200);
  assert.deepEqual((await models.json()).data.map(m => m.id), ['gpt-test']);
  assert.equal((await fetch(`${url}/v1/models`, { headers: { ...headers, Origin: 'https://evil.test' } })).status, 403);
});

test('Chat Completions non-streaming probe runs upstream as Responses streaming', async t => {
  let seen = 0;
  const url = await bridge(t, async (target, opts) => {
    seen++;
    assert.ok(target.endsWith('/responses'));
    assert.equal(opts.headers.Authorization, 'Bearer fake-oauth-token');
    const payload = JSON.parse(opts.body);
    assert.equal(payload.store, false);
    assert.equal(payload.stream, true);
    assert.equal(payload.input.length, 1);
    assert.equal(payload.tools[0].tools[0].name, 'echo_test');
    return sse({ type: 'response.output_item.done', item: { type: 'function_call', name: 'bibliotheca.echo_test',
      call_id: 'echo1', arguments: '{"value":"ok"}' } },
    { type: 'response.completed', response: { usage: { input_tokens: 20, output_tokens: 4, total_tokens: 24 } } });
  });
  const response = await post(url, body([
    { role: 'system', content: 'This is a tool-calling capability test. You must call echo_test.' },
    { role: 'user', content: 'Call echo_test with value ok.' },
  ], false, [{ type: 'function', function: { name: 'echo_test', description: 'Probe',
    parameters: { type: 'object', properties: { value: { type: 'string' } } } } }]));
  assert.equal(response.status, 200);
  const json = await response.json();
  assert.equal(json.choices[0].message.tool_calls[0].function.name, 'echo_test');
  assert.equal(json.usage.total_tokens, 24);
  assert.equal(seen, 1);
});

test('two-round streaming tool call retains call_id and opaque reasoning locally', async t => {
  let count = 0;
  const url = await bridge(t, async (_url, opts) => {
    const payload = JSON.parse(opts.body);
    assert.equal(payload.stream, true);
    assert.equal(payload.store, false);
    assert.ok(payload.tools[0].tools.some(x => x.name === 'search_corpus'));
    count++;
    if (count === 1) {
      assert.equal(payload.input.length, 1);
      return sse({ type: 'response.output_item.done', item: { type: 'reasoning', id: 'rs_1', encrypted_content: 'ENCRYPTED-OPAQUE-TEST' } },
        { type: 'response.output_item.done', item: { type: 'function_call', name: 'bibliotheca.search_corpus',
          call_id: 'call123', arguments: '{"query":"gratia"}' } },
        { type: 'response.completed', response: { usage: { input_tokens: 11, output_tokens: 5 } } });
    }
    assert.equal(payload.input.length, 4);
    assert.deepEqual(payload.input[1], { type: 'reasoning', id: 'rs_1', encrypted_content: 'ENCRYPTED-OPAQUE-TEST' });
    assert.deepEqual(payload.input[2], { type: 'function_call', name: 'bibliotheca.search_corpus',
      call_id: 'call123', arguments: '{"query":"gratia"}' });
    assert.deepEqual(payload.input[3], { type: 'function_call_output', call_id: 'call123', output: '{"total":3}' });
    return sse({ type: 'response.output_text.delta', delta: 'Três páginas encontradas.' },
      { type: 'response.completed', response: { usage: { input_tokens: 20, output_tokens: 6, total_tokens: 26 } } });
  });
  const first = await post(url, body([{ role: 'user', content: 'Procure gratia' }]));
  assert.equal(first.status, 200);
  const firstText = await first.text();
  assert.match(firstText, /tool_calls/);
  assert.match(firstText, /"name":"search_corpus"/);
  assert.ok(!firstText.includes('ENCRYPTED-OPAQUE-TEST'));
  const second = await post(url, body([
    { role: 'user', content: 'Procure gratia' },
    { role: 'assistant', content: null, tool_calls: [{ id: 'call123', type: 'function',
      function: { name: 'search_corpus', arguments: '{"query":"gratia"}' } }] },
    { role: 'tool', tool_call_id: 'call123', content: '{"total":3}' },
  ]));
  assert.equal(second.status, 200);
  const secondText = await second.text();
  assert.match(secondText, /Três páginas encontradas/);
  assert.match(secondText, /"finish_reason":"stop"/);
  assert.equal(count, 2);
});

test('rejects arbitrary tools, host scope escapes, malformed or missing bearer', async t => {
  const url = await bridge(t, async () => { throw new Error('Should not call upstream'); });
  assert.equal((await post(url, body([{role:'user',content:'Hi'}]), { Origin: PUBLIC_ORIGIN })).status, 401);
  const wrong = await post(url, body([{role:'user',content:'Hi'}], false,
    [{type:'function', function: {name:'exec_shell',description:'shell',parameters:{type:'object'}}}]));
  assert.equal(wrong.status, 400);
  const evil = await post(url, body([{role:'user',content:'Hi'}]), {
    ...headers, Origin: 'https://other.example',
  });
  assert.equal(evil.status, 403);
  assert.throws(() => chatToResponses(body([{role:'user',content:'x'}],true,[{type:'mcp'}]),new LocalReasoningStore()));
});

test('idle cut after HTTP 200 returns an SSE error instead of a successful terminator', async t => {
  const url = await bridge(t, async (_url, options) => {
    assert.equal(JSON.parse(options.body).bibliotheca_timeouts, undefined);
    return new Response(new ReadableStream({
      start(controller) {
        controller.enqueue(new TextEncoder().encode('data: {"type":"response.output_text.delta","delta":"Partial"}\n\n'));
      },
    }));
  });
  const response = await post(url, {
    ...body([{ role: 'user', content: 'Long report' }]),
    bibliotheca_timeouts: { idle: 1, renew: true },
  });
  assert.equal(response.status, 200);
  const text = await response.text();
  assert.match(text, /Partial/);
  assert.match(text, /timeout_idle/);
  assert.doesNotMatch(text, /\[DONE\]|"finish_reason":"stop"/);
});

test('before headers a connection timeout returns 504, invalid settings return 400', async t => {
  const url = await bridge(t, async (_url, { signal }) => new Promise((_, reject) => {
    signal.addEventListener('abort', () => reject(signal.reason), { once: true });
  }));
  const payload = body([{ role: 'user', content: 'Long report' }]);
  assert.equal((await post(url, { ...payload, bibliotheca_timeouts: { connect: -1 } })).status, 400);
  const response = await post(url, { ...payload, bibliotheca_timeouts: { connect: 1 } });
  assert.equal(response.status, 504);
  assert.equal((await response.json()).error.code, 'timeout_connect');
});

test('active upstream data extends the configured deadline for aggregated chat too', async t => {
  const url = await bridge(t, async () => new Response(new ReadableStream({
    async start(controller) {
      const encoder = new TextEncoder();
      for (const delta of ['Long', ' answer']) {
        await new Promise(resolve => setTimeout(resolve, 600));
        controller.enqueue(encoder.encode(`data: ${JSON.stringify({ type: 'response.output_text.delta', delta })}\n\n`));
      }
      controller.enqueue(encoder.encode('data: {"type":"response.completed"}\n\n'));
      controller.close();
    },
  })));
  const response = await post(url, {
    ...body([{ role: 'user', content: 'Long report' }], false),
    bibliotheca_timeouts: { total: 1, idle: 1, renew: true },
  });
  assert.equal(response.status, 200);
  const result = await response.json();
  assert.equal(result.choices[0].message.content, 'Long answer');
  assert.equal(result.choices[0].finish_reason, 'stop');
});
