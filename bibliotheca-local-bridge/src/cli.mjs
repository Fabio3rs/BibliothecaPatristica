#!/usr/bin/env node
import { LocalStore } from './storage.mjs';
import { login, TokenManager, revokeAndClear } from './oauth.mjs';
import { listModels, openResponseStream, printResponseStream } from './openai.mjs';
import { createBridgeServer } from './proxy.mjs';

const store = new LocalStore();
const manager = new TokenManager({ store });
const [command = 'help', ...args] = process.argv.slice(2);

async function main() {
  if (Number(process.versions.node.split('.')[0]) < 24) {
    throw new Error('Este protótipo requer Node.js 24 ou superior.');
  }
  if (command === 'help' || command === '--help') {
    console.log(`Bibliotheca Patristica — OAuth local bridge (prototype)

  node src/cli.mjs login [--no-browser] [--new-account]
  node src/cli.mjs status
  node src/cli.mjs models
  node src/cli.mjs ask MODEL "Pergunta de teste"
  node src/cli.mjs serve
  node src/cli.mjs logout

Dados locais: ${store.filename}
Não publica nada no GitHub nem usa sua chave de API.`);
  } else if (command === 'login') {
    const record = await login({ store, noBrowser: args.includes('--no-browser'), newClient: args.includes('--new-account') });
    console.log(`\nAutorizado: ${record.email || record.subject}\nChatGPT plan usage: ${record.scopes.includes('chatgpt.tokens.use.direct') ? 'concedido' : 'NÃO concedido'}`);
  } else if (command === 'status') {
    const state = await store.initialize();
    const record = state.credentials;
    console.log(record ? JSON.stringify({
      connected: Boolean(record.refreshToken), email: record.email,
      clientId: record.clientId, scopes: record.scopes, expiresAt: new Date(record.expiresAt).toISOString()
    }, null, 2)
      : 'Nenhuma conta conectada. Execute: node src/cli.mjs login');
  } else if (command === 'models') {
    const items = await listModels({ manager });
    if (!items.length) console.log('Nenhum modelo com visibility=list foi retornado.');
    else for (const item of items) console.log(`${item.slug}\t${item.displayName}`);
  } else if (command === 'ask') {
    const [model, ...prompt] = args;
    if (!model || !prompt.length) throw new Error('Uso: ask MODELO "Pergunta de teste"');
    const response = await openResponseStream({
      manager, body: {
        model, input: [{ role: 'user', content: prompt.join(' ') }],
      }, signal: AbortSignal.timeout(120000)
    });
    await printResponseStream(response);
  } else if (command === 'serve') {
    const bridge = createBridgeServer({ manager });
    await bridge.listen();
    console.log(`Proxy local: http://127.0.0.1:${bridge.port}
Origem web autorizada: https://fabio3rs.github.io
Token de pareamento TEMPORÁRIO (não é token OAuth):\n${bridge.pairingToken}

No AgentChat, cole esta chave no campo API Key. Header: Authorization: Bearer <chave>.\nCtrl+C para encerrar.
O token de pareamento muda toda vez que o proxy reinicia.`);
    const stop = async () => { await bridge.close(); process.exit(0); };
    process.once('SIGINT', stop); process.once('SIGTERM', stop);
  } else if (command === 'logout') {
    const result = await revokeAndClear({ store });
    console.log(result.revoked ? 'Sessão revogada e credenciais locais limpas.'
      : 'Credenciais locais limpas; revogação remota não pôde ser confirmada. Confira as conexões em Configurações do ChatGPT.');
  } else throw new Error(`Comando desconhecido: ${command}`);
}
main().catch(err => { console.error(`ERRO: ${err.message}`); process.exitCode = 1; });
