// Cole este script no DevTools da própria página
// https://fabio3rs.github.io/BibliothecaPatristica/
// A chave local de pareamento é mostrada no terminal por `node src/cli.mjs serve`.
// Não salve o token em localStorage/cookies neste protótipo.
(async () => {
  const pairingToken = prompt('Token TEMPORÁRIO de pareamento exibido no terminal:');
  if (!pairingToken) return;
  const root = 'http://127.0.0.1:1456';
  const headers = { Authorization: `Bearer ${pairingToken}` };
  const options = { mode: 'cors', targetAddressSpace: 'loopback' };
  const modelResult = await fetch(`${root}/api/models`, {
    ...options, headers,
  });
  if (!modelResult.ok) throw new Error(`Modelos: HTTP ${modelResult.status} — ${await modelResult.text()}`);
  const { models } = await modelResult.json();
  console.table(models);
  const selected = prompt('Modelo para testar:', models?.[0]?.slug || '');
  if (!selected) return;
  const reply = await fetch(`${root}/api/responses`, {
    ...options,
    method: 'POST',
    headers: { ...headers, 'Content-Type': 'application/json' },
    body: JSON.stringify({
      model: selected,
      input: [{ role: 'user', content: 'Responda em uma frase: o que é a Patrologia Latina?' }],
    }),
  });
  if (!reply.ok) throw new Error(`Responses: HTTP ${reply.status} — ${await reply.text()}`);
  let buffer = ''; let complete = false;
  const decoder = new TextDecoder();
  for await (const bytes of reply.body) {
    buffer += decoder.decode(bytes, { stream: true }).replace(/\r\n/g, '\n');
    while (buffer.includes('\n\n')) {
      const position = buffer.indexOf('\n\n');
      const eventBlock = buffer.slice(0, position);
      buffer = buffer.slice(position + 2);
      for (const line of eventBlock.split('\n')) {
        if (!line.startsWith('data:')) continue;
        try {
          const event = JSON.parse(line.slice(5));
          if (event.type === 'response.output_text.delta') console.log(event.delta);
          if (event.type === 'response.completed') complete = true;
          if (event.type === 'response.failed' || event.type === 'response.incomplete')
            console.error('Falha:', event.response?.error || event.type);
        } catch { /* Ignore [DONE] sentinel. */ }
      }
    }
  }
  if (!complete) console.warn('Stream terminou sem response.completed.');
})();
