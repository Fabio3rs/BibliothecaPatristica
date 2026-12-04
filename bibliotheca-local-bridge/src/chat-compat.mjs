// A small, intentionally application-scoped Chat Completions facade for
// Bibliotheca Patristica. The OAuth session stays inside the Node process.
// This is a compatibility adapter, not a general-purpose OpenAI proxy.
import { TOOL_NAMES } from './openai.mjs';

// The AgentChat's existing connection probe uses one fixed no-op function.
const ALLOWED_NAMES = new Set([...TOOL_NAMES, 'echo_test']);
const fnName = name => String(name || '').replace(/^bibliotheca\./, '');
const asText = value => typeof value === 'string' ? value : (value == null ? '' : JSON.stringify(value));
const checkedTool = name => {
  const normalized = fnName(name);
  if (!ALLOWED_NAMES.has(normalized)) throw new Error(`Unsupported Bibliotheca function: ${normalized}`);
  return normalized;
};

// In-memory, short-lived opaque reasoning/state items. Never put these values
// into a browser response or on disk. Used when a multi-round tool call
// returns a completed encrypted reasoning item alongside the function call.
export class LocalReasoningStore {
  constructor(maxEntries = 128, ttlMs = 20 * 60_000) {
    this.items = new Map(); this.maxEntries = maxEntries; this.ttlMs = ttlMs;
  }
  get(callId) {
    const entry = this.items.get(callId);
    if (!entry) return null;
    if (entry.expiresAt <= Date.now()) { this.items.delete(callId); return null; }
    return entry;
  }
  remember(calls, reasoningItems) {
    if (!calls.length) return;
    const copy = (reasoningItems || []).filter(item => item?.type === 'reasoning'
      && typeof item.encrypted_content === 'string')
      .map(item => ({
        type: 'reasoning', ...(item.id ? { id: item.id } : {}),
        encrypted_content: item.encrypted_content,
        ...(Array.isArray(item.summary) ? { summary: item.summary } : {})
      }));
    const expiresAt = Date.now() + this.ttlMs;
    for (const call of calls) {
      this.items.set(call.call_id, { expiresAt, reasoning: copy, call });
    }
    while (this.items.size > this.maxEntries) this.items.delete(this.items.keys().next().value);
  }
}

export function chatToResponses(body, store = new LocalReasoningStore()) {
  if (!body || Array.isArray(body) || typeof body !== 'object') throw new Error('Chat request must be an object.');
  if (typeof body.model !== 'string' || body.model.length > 128) throw new Error('Invalid model.');
  if (!Array.isArray(body.messages) || body.messages.length === 0 || body.messages.length > 120) {
    throw new Error('Invalid chat message list.');
  }
  if (body.tool_choice != null && !['auto', 'none'].includes(body.tool_choice)) throw new Error('Unsupported tool_choice.');
  const prompts = [];
  const input = [];
  for (const message of body.messages) {
    if (!message || typeof message !== 'object') throw new Error('Invalid message.');
    switch (message.role) {
      case 'system':
      case 'developer':
        prompts.push(asText(message.content));
        break;
      case 'user':
        if (typeof message.content !== 'string') throw new Error('Only text inputs are supported in Chat Completions facade.');
        input.push({ role: 'user', content: message.content });
        break;
      case 'assistant': {
        if (typeof message.content === 'string' && message.content) input.push({ role: 'assistant', content: message.content });
        if (message.tool_calls) {
          if (!Array.isArray(message.tool_calls) || message.tool_calls.length > 7) throw new Error('Invalid assistant tool_calls.');
          let reasoningRestored = false;
          for (const call of message.tool_calls) {
            const id = call?.id;
            if (typeof id !== 'string' || id.length > 256) throw new Error('Invalid tool call ID.');
            const name = checkedTool(call?.function?.name);
            const argumentsString = asText(call?.function?.arguments);
            const prior = store.get(id);
            if (prior?.reasoning?.length && !reasoningRestored) {
              input.push(...prior.reasoning); reasoningRestored = true;
            }
            // Preserve the original, model-emitted function call when available.
            // The upstream namespace can carry a qualified function name.
            input.push(prior?.call || { type: 'function_call', call_id: id, name, arguments: argumentsString });
          }
        }
        break;
      }
      case 'tool': {
        if (typeof message.tool_call_id !== 'string' || message.tool_call_id.length > 256) {
          throw new Error('Invalid tool result call ID.');
        }
        input.push({ type: 'function_call_output', call_id: message.tool_call_id, output: asText(message.content) });
        break;
      }
      default: throw new Error(`Unsupported role: ${message.role}`);
    }
  }
  if (!input.length || input.length > 128) throw new Error('Invalid Responses input length.');
  const tools = Array.isArray(body.tools) ? body.tools : [];
  if (tools.length > 8) throw new Error('Too many tool definitions.');
  const names = new Set();
  const defined = tools.map(tool => {
    if (tool?.type !== 'function' || !tool.function || typeof tool.function !== 'object') {
      throw new Error('Unsupported chat tool type.');
    }
    const fn = tool.function;
    const name = checkedTool(fn.name);
    if (names.has(name) || typeof fn.description !== 'string' || fn.description.length > 6000 ||
      !fn.parameters || typeof fn.parameters !== 'object' || fn.parameters.type !== 'object') {
      throw new Error('Invalid tool definition.');
    }
    names.add(name);
    return { type: 'function', name, description: fn.description, parameters: fn.parameters, strict: false };
  });
  // echo_test is only used by AgentChat connection probe; it may not coexist
  // with the real research tools. The proxy never executes it.
  if (names.has('echo_test') && (names.size !== 1 || defined.length !== 1)) {
    throw new Error('echo_test must be used by itself.');
  }
  const instructions = prompts.join('\n\n');
  const responseBody = {
    model: body.model, input,
    ...(instructions ? { instructions } : {}),
    ...(defined.length && body.tool_choice !== 'none' ? {
      tools: [{
        type: 'namespace', name: 'bibliotheca',
        description: 'Bibliotheca Patristica research functions for the local client.', tools: defined
      }]
    } : {}),
  };
  return { responseBody, stream: body.stream === true, model: body.model };
}

export async function* parseSse(body) {
  const decoder = new TextDecoder();
  let buffer = '';
  for await (const bytes of body) {
    buffer += decoder.decode(bytes, { stream: true });
    // Handles both CRLF and LF and event boundaries split across chunks.
    while (/\r?\n\r?\n/.test(buffer)) {
      const match = /\r?\n\r?\n/.exec(buffer);
      const part = buffer.slice(0, match.index); buffer = buffer.slice(match.index + match[0].length);
      const raw = part.replace(/\r/g, '').split('\n').filter(line => line.startsWith('data:'))
        .map(line => line.slice(5).trim()).join('\n');
      if (!raw || raw === '[DONE]') continue;
      try { yield JSON.parse(raw); } catch { throw new Error('Invalid upstream SSE event.'); }
    }
    if (buffer.length > 512 * 1024) throw new Error('Oversized upstream SSE event.');
  }
  buffer += decoder.decode();
  if (buffer.trim()) throw new Error('Upstream SSE stream ended mid-event.');
}

const usageToChat = usage => usage && {
  prompt_tokens: Number(usage.input_tokens || 0),
  completion_tokens: Number(usage.output_tokens || 0),
  total_tokens: Number(usage.total_tokens || ((usage.input_tokens || 0) + (usage.output_tokens || 0))),
};
function asChatCall(item) {
  const name = checkedTool(item.name);
  if (!item.call_id || typeof item.arguments !== 'string') throw new Error('Incomplete function call.');
  return { id: item.call_id, type: 'function', function: { name, arguments: item.arguments } };
}
function failure(event) {
  const e = event.response?.error || event.error || {};
  const code = typeof e.code === 'string' ? e.code : event.type;
  const message = typeof e.message === 'string' ? e.message : code;
  return { code, message: message.slice(0, 500) };
}
const chatChunk = (model, delta, finish_reason = null, usage = undefined) => ({
  id: 'bibliotheca-local', object: 'chat.completion.chunk', created: Math.floor(Date.now() / 1000), model,
  choices: [{ index: 0, delta, finish_reason }], ...(usage ? { usage } : {}),
});

// The bridge's streaming converter supports ChatAgent's incremental text and
// function-call chunks, while the OpenAI request itself remains streaming.
export async function* chatFrames(upstream, { model, store }) {
  let completed = false; let failed = false;
  let text = ''; const calls = []; const reasoning = [];
  yield chatChunk(model, { role: 'assistant' });
  for await (const event of parseSse(upstream.body)) {
    if (event.type === 'response.output_text.delta' && typeof event.delta === 'string') {
      text += event.delta;
      yield chatChunk(model, { content: event.delta });
    } else if (event.type === 'response.output_item.done' && event.item?.type === 'reasoning') {
      reasoning.push(event.item);
    } else if (event.type === 'response.output_item.done' && event.item?.type === 'function_call') {
      const call = event.item;
      const normalized = asChatCall(call);
      calls.push({ call_id: call.call_id, name: call.name, arguments: call.arguments, type: 'function_call' });
      yield chatChunk(model, { tool_calls: [{ index: calls.length - 1, ...normalized }] });
    } else if (event.type === 'response.completed') {
      completed = true;
      store.remember(calls, reasoning);
      yield chatChunk(model, {}, calls.length ? 'tool_calls' : 'stop', usageToChat(event.response?.usage));
      return;
    } else if (['response.failed', 'response.incomplete', 'error'].includes(event.type)) {
      failed = true;
      const err = failure(event);
      throw Object.assign(new Error(err.message), { code: err.code });
    }
  }
  if (!completed && !failed) throw new Error('Upstream ended without response.completed.');
}

export async function chatJson(upstream, { model, store }) {
  let complete = false; let text = '';
  const calls = []; const reasoning = []; let usage;
  for await (const event of parseSse(upstream.body)) {
    if (event.type === 'response.output_text.delta') text += event.delta || '';
    else if (event.type === 'response.output_item.done' && event.item?.type === 'reasoning') reasoning.push(event.item);
    else if (event.type === 'response.output_item.done' && event.item?.type === 'function_call') {
      const call = event.item;
      asChatCall(call);
      calls.push({ call_id: call.call_id, name: call.name, arguments: call.arguments, type: 'function_call' });
    } else if (event.type === 'response.completed') {
      complete = true; usage = usageToChat(event.response?.usage); break;
    } else if (['response.failed', 'response.incomplete', 'error'].includes(event.type)) {
      const err = failure(event); throw Object.assign(new Error(err.message), { code: err.code });
    }
  }
  if (!complete) throw new Error('Upstream ended without response.completed.');
  store.remember(calls, reasoning);
  const tool_calls = calls.map(asChatCall);
  return {
    id: 'bibliotheca-local', object: 'chat.completion', created: Math.floor(Date.now() / 1000), model,
    choices: [{
      index: 0, finish_reason: tool_calls.length ? 'tool_calls' : 'stop',
      message: { role: 'assistant', content: text || null, ...(tool_calls.length ? { tool_calls } : {}) }
    }],
    ...(usage ? { usage } : {}),
  };
}

export function sseChunk(value) { return `data: ${JSON.stringify(value)}\n\n`; }
export function sseError(error) {
  return sseChunk({ error: { code: error.code || 'bridge_error', message: String(error.message || error).slice(0, 400) } });
}
