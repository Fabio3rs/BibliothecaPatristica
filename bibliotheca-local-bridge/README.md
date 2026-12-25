# Bibliotheca Patristica — ChatGPT OAuth local bridge (protótipo pessoal)

Protótipo experimental **0.2.0-local**, fora do repositório da Bibliotheca, com Node.js **24+**.
Não precisa de `sudo`, `npm install` nem de API key. Ele usa o fluxo open-source
**Sign in with ChatGPT** (registro dinâmico + PKCE + OIDC) e a **Responses API pública**.

**Avisos antes de começar**

- O login e a quota dependem da elegibilidade da sua conta e de o fluxo estar disponível.
  Não há fallback automático para faturamento da OpenAI API.
- Esta versão foi testada com **OAuth e Responses simulados**; nenhum login real em
  uma conta OpenAI foi executado na construção deste pacote.
- O proxy agora oferece também uma fachada **Chat Completions → Responses API**
  para o `AgentChat` atual. Foi exercitada com mocks (inclusive tool calls e streaming),
  mas **a integração completa não foi testada contra a OpenAI com OAuth real**.
- A aplicabilidade do fluxo open-source a um frontend servido por GitHub Pages e
  executado localmente continua uma questão de elegibilidade não esclarecida
  explicitamente na documentação. Use inicialmente só para testar sua própria conta.

## 1. Executar

```sh
node --version                 # 24.x ou superior
npm test                       # 14 testes offline; sem dependências externas
node src/cli.mjs login         # OAuth no navegador, porta 1455
node src/cli.mjs status        # Mostra a conta e os escopos (sem tokens)
node src/cli.mjs models        # Lista os modelos autorizados para a conta
node src/cli.mjs ask MODELO "Explique em uma frase o que é a Patrologia Latina."
```

Escolha `MODELO` a partir da saída real de `models`. Não use modelos presumidos.

Se `xdg-open` não abrir o navegador, utilize `node src/cli.mjs login --no-browser`
e abra manualmente a URL exibida. A autorização retorna por
`http://127.0.0.1:1455/auth/callback` (a porta precisa estar livre).

No primeiro login, o aplicativo envia `client_id=dynamic_agent_client`, um
`ext_agent_host_id` UUID estável e o nome **Bibliotheca Patristica**. O callback
fornece o `client_id` definitivo, que é validado e reutilizado nos próximos logins.
O token de ID tem assinatura verificada com as chaves JWKS oficiais, além de
verificações de issuer, audience, nonce, vencimento e assunto.

Credenciais são salvas em:

```text
${XDG_CONFIG_HOME:-$HOME/.config}/bibliotheca-local-bridge/state.json
```

No Linux, diretório `0700` e arquivo `0600`, com escrita temporária e rename.
Após sair, o aplicativo preserva apenas o vínculo não secreto de conta/client_id
para reautorização; os tokens são limpos.
O arquivo contém os tokens OAuth e deve ser mantido privado. Ele **não fica**
na pasta descompactada, nem é enviado ao GitHub. Tokens são rotacionados no
refresh; o programa evita renovações simultâneas **no mesmo processo**.

**Limitação do protótipo:** não execute vários processos que possam renovar o
mesmo refresh token ao mesmo tempo (por exemplo, `models`/`ask` e `serve`
concorrentemente próximos da expiração). A futura integração deve acrescentar
um lock entre processos ou armazenamento gerenciado por um processo único.

## 2. Proxy localhost e teste no navegador

```sh
node src/cli.mjs serve
```

Ele escuta **apenas `127.0.0.1:1456`**, imprime um token de pareamento
**temporário** e permite **somente a origem** `https://fabio3rs.github.io`
para chamadas CORS. O segredo de pareamento muda a cada inicialização.

## 2.1. Usar diretamente nas configurações do AgentChat

Com o proxy rodando após `login`, abra a Bibliotheca e configure o AgentChat:

```text
API URL: http://127.0.0.1:1456/v1
API Key: <TOKEN TEMPORÁRIO EXIBIDO NO TERMINAL>
Modelo: <slug retornado por `node src/cli.mjs models`>
```

O AgentChat já envia `Authorization: Bearer <API Key>` automaticamente.
Esse valor é **somente a chave local de pareamento**; não é access token OAuth,
não é API key da OpenAI e nunca vai para `api.openai.com`.
O proxy verifica essa chave com comparação em tempo constante e coloca o
verdadeiro token OAuth apenas na requisição server-to-server à Responses API.

A chave local permanece em memória no proxy e muda a cada `serve`; será
necessário atualizá-la no AgentChat após reiniciar o processo. **Não marque
nenhuma opção de persistência de credenciais do navegador** para este teste.
Na versão atual do site, o campo API Key fica no DOM enquanto o agente está
conectado, o que exige confiar nos scripts executados pela origem GitHub Pages.

Use **Testar conexão**. O teste faz uma função local `echo_test` para verificar
o funcionamento do protocolo; o proxy a permite apenas como ferramenta única.

Rotas disponíveis:

| Endpoint | Função |
| --- | --- |
| `GET /health` | Detectar o processo (não revela conta nem tokens) |
| `GET /api/models` | Modelos nativos da conta (pareamento obrigatório) |
| `POST /api/responses` | Streaming nativo da Responses API (pareamento obrigatório) |
| `GET /v1/models` | Catálogo no formato Chat Completions para o AgentChat |
| `POST /v1/chat/completions` | Traduz `messages`, `tools`, eventos SSE e tool calls para Responses |

`POST /api/responses` aceita apenas `model`, `input`, `instructions` e `tools`.
O proxy fixa `store:false` e `stream:true` e restringe ferramentas ao namespace
`bibliotheca` e aos sete nomes das ferramentas do projeto (mais `echo_test`
exclusivamente no teste de conexão). Outros endpoints,
integrações hospedadas e opções de faturamento são recusados.

Para o smoke test nativo (opcional), abra
`https://fabio3rs.github.io/BibliothecaPatristica/` e cole o conteúdo do arquivo
`examples/browser-smoke-test.js` no Console do DevTools. Quando solicitado,
cole o **token de pareamento**, e depois selecione um dos modelos listados.
Alguns navegadores vão pedir autorização para acesso ao localhost (Local Network Access).

O script de console testa uma inferência simples por `/api/responses`.
O ciclo de ferramentas no AgentChat é atendido pela fachada `/v1/chat/completions`.

O adaptador em `src/chat-compat.mjs` converte Chat Completions em Responses,
passando somente `model`, `instructions`, `input` e ferramentas do namespace
`bibliotheca`. A opção `stream: false` usada no teste de conexão e na
compactação do AgentChat é atendida localmente por agregação do stream upstream.
O token sharing continua enviando **`stream: true` e `store: false`** à OpenAI.

Itens de raciocínio criptografado e chamadas de função originais são mantidos
**apenas na memória do processo proxy**, associados a `call_id`, para continuidade
entre rodadas. Reiniciar o proxy em meio a uma rodada pode invalidar essa
continuidade. Outros formatos de saída/modelos podem exigir alterações após
testes reais. O adaptador não pretende compatibilidade universal com a API.

Alternativamente, teste sem navegador, usando o token mostrado no terminal:

```sh
curl -sS \
  -H 'Authorization: Bearer COLE_SEU_TOKEN_TEMPORARIO_AQUI' \
  http://127.0.0.1:1456/api/models
```

**Nunca envie ao proxy a senha, cookies de sessão do ChatGPT ou uma API key.**
O fluxo OAuth é feito exclusivamente no domínio oficial `auth.openai.com`.

## 3. Desconectar

```sh
node src/cli.mjs logout
```

O comando tenta revogar o refresh token e limpa os tokens locais. Quando
não for possível confirmar a revogação remota, avisa para verificar as
conexões em Configurações do ChatGPT.

## 4. Segurança e limites conhecidos

- Sem `0.0.0.0`, sem listener público, sem proxy HTTP de URL arbitrária.
- Validação de `Host`, `Origin`, CORS e token de pareamento via `Authorization`,
  métodos, Content-Type, tamanho de JSON e limite de 2 requisições simultâneas.
- O preflight CORS aceita explicitamente `Authorization, Content-Type`.
  O preflight não envia o segredo local. Permissões LNA do navegador podem ser
  necessárias mesmo com CORS funcionando. O cabeçalho antigo de PNA é retornado
  apenas por compatibilidade quando solicitado; ele não substitui LNA.
- O domínio `fabio3rs.github.io` é uma origem compartilhada por todos os seus
  projetos GitHub Pages. **CORS não isola caminhos**. Mantenha o token em memória,
  use pareamento e evite colá-lo em páginas de terceiros.
- Tokens OAuth não são retornados à página e nunca entram no protocolo de
  resposta. O arquivo local não é criptografado em repouso; um processo que já
  executa com o mesmo usuário Linux pode lê-lo.
- O endpoint aceita apenas requisições do aplicativo Bibliotheca e não fornece
  um gateway geral para arbitrárias APIs ou ferramentas. Este protótipo não deve
  ser redistribuído sem revisão de segurança, lock entre processos e a resolução
  de elegibilidade do fluxo híbrido.
- As respostas da OpenAI continuam sendo transmitidas à OpenAI para inferência.
  `store:false` não significa que a OpenAI jamais receba/processa o contexto.
- Se a quota acabar, a API retorna erro. Não há chamada para endpoints ChatGPT
  internos nem fallback para chaves faturáveis.
- Uma resposta só é sucesso quando o stream termina com `response.completed`;
  `response.failed`, `response.incomplete` e interrupções devem ser tratados.
- A fachada Chat Completions é experimental: foi testada com SSE simulado,
  chamadas de ferramentas de duas rodadas e preservação de reasoning opaco,
  sem verificar o comportamento real dos modelos autorizados.
- O proxy também aceita `echo_test` somente para teste de conexão, sem
  capacidade de executar comandos locais ou ferramentas arbitrárias.

## Referências oficiais consultadas em novembro/2026

- [Sign-in open source](https://developers.openai.com/siwc/token-sharing-open-source/sign-in)
- [Modelos e inferência](https://developers.openai.com/siwc/token-sharing-open-source/models-and-inference)
- [Sessões e renovação](https://developers.openai.com/siwc/token-sharing-open-source/profiles-and-sessions)
- [Limitações da modalidade](https://developers.openai.com/siwc/token-sharing-open-source/preview-limitations)
- [Termos do SIWC](https://openai.com/policies/sign-in-with-chatgpt-terms/)

- [MDN: CORS e Authorization](https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Access-Control-Allow-Headers)

## Prazos de inferência

Os comandos `serve` e `ask` usam os seguintes valores por requisição.

| Variável de ambiente | Padrão | Efeito |
| --- | --- | --- |
| `BIBLIOTHECA_CONNECT_SECONDS` | 30 | Tempo até receber os cabeçalhos da resposta |
| `BIBLIOTHECA_IDLE_SECONDS` | 120 | Espera pelo primeiro trecho e entre trechos do corpo da resposta |
| `BIBLIOTHECA_TOTAL_SECONDS` | 900 | Prazo da inferência, incluindo a conexão |
| `BIBLIOTHECA_RENEW_ON_DATA` | `false` | Com `true`, cada trecho recebido reinicia também o prazo de inferência |

Os tempos aceitam de 1 a 86400 segundos inteiros. Com renovação, uma transmissão ativa pode continuar sem limite absoluto de duração. O prazo de inatividade continua em vigor. Para iniciar com renovação e tolerar até cinco minutos de silêncio, execute

```sh
BIBLIOTHECA_IDLE_SECONDS=300 BIBLIOTHECA_RENEW_ON_DATA=true node src/cli.mjs serve
```

No AgentChat, **Configurar → Opções avançadas → Tempos da Bridge local** permite substituir os padrões por requisição em `http://127.0.0.1:1456/v1`. Os campos vazios e a opção automática respeitam o ambiente do processo. O objeto opcional `bibliotheca_timeouts` aceita `connect`, `idle`, `total` e `renew` em Chat Completions e fica na Bridge. O teste de conexão tem seu próprio prazo curto.

Reinicie a Bridge após atualizar o código ou alterar o ambiente e cole o novo token de pareamento. Antes dos cabeçalhos, um prazo expirado gera HTTP 504. Em uma transmissão já iniciada, a Bridge envia um erro SSE com código `timeout_connect`, `timeout_idle` ou `timeout_total` e encerra sem sinalizar sucesso. O chat preserva o texto parcial na tela. Tentar novamente solicita outra resposta com o histórico de ferramentas já concluídas.
