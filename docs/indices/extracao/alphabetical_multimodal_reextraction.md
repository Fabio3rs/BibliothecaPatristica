# Reextração multimodal dos índices — leitura v2

Também está disponível o perfil experimental `--extraction-profile literal-v1`
com `--pilot literal-20`: OCR completo e uma imagem integral, sem interpretação
de numeração. Exige `--mode ocr-image --neighbors 0 --context-images never`.
Configuração, comandos e limitações estão em
[alphabetical_literal20_plan.md](../../historico/2026/multimodal/alphabetical_literal20_plan.md). O perfil v2
descrito abaixo continua disponível e permanece o default.

Implementação em 2026-11-03. A execução usa Python e HTTP, sem Codex CLI, sessões,
subagentes, ferramentas do modelo ou navegador. O piloto não altera o SQLite e
não chama localizadores nem Jev. A hipótese a testar é se a imagem melhora a
segmentação e a atribuição editorial. O piloto v1 revelou falhas de validação e truncamento;
a v2 foi validada offline e ainda precisa de avaliação paga pelo usuário.

Arquivos desta implementação:

- CLIs: `scripts/reextract_alphabetical_multimodal.py`,
  `scripts/benchmark_alphabetical_multimodal.py` e
  `scripts/apply_alphabetical_reextraction_revision.py`.
- Módulos novos em `tools/indexing/multimodal/`: `contract.py`, `sources.py`,
  `pairing.py`, `http.py`, `validation.py`, `staging.py`, `runner.py`,
  `benchmark.py`, `reading.py`, `alignment.py`, `audit.py` e `__init__.py`.
- Schemas: `schemas/alphabetical_multimodal_extraction.schema.json` e
  `schemas/alphabetical_multimodal_contract_sources.json` e
  `schemas/alphabetical_reading.schema.json`.
- Testes: `tests/test_multimodal_reextraction.py`, `tests/test_multimodal_loopback.py`
  `tests/test_multimodal_reading.py` e `tests/fixtures/multimodal_verification_v1.json`.
- Este documento; `requirements.txt` recebeu somente a dependência `jsonschema`.

## Executar e inspecionar

O ambiente precisa das dependências do projeto, incluindo `requests`, `Pillow` e
`jsonschema`. Não há instalação nem configuração de credenciais automática.

```bash
# Preparação das 12 páginas: nenhuma chave ou chamada externa necessária.
python scripts/reextract_alphabetical_multimodal.py \
  --pilot problematic-12 --mode ocr-image-crops --image-detail original \
  --no-api --out data/index_reextraction/pilot_prepare

# Inspecionar uma página. A prévia substitui base64 por hashes/IDs das imagens.
python scripts/reextract_alphabetical_multimodal.py \
  --volume PG113 --page 653 --mode ocr-image-crops \
  --no-api --show-payload --out data/index_reextraction/pg113_653_prepare

# Executar quando desejar, com LLM_API_KEY ou OPENAI_API_KEY já no ambiente.
python scripts/reextract_alphabetical_multimodal.py \
  --provider openai --model gpt-5.4-mini --service-tier flex --reasoning-effort medium \
  --image-detail original --mode ocr-image-crops \
  --pilot problematic-12 --limit 12 --workers 2 --max-cost-usd 2 \
  --dry-run --verbose --out data/index_reextraction/pilot_v2_001

# Retomar: repetir os argumentos e acrescentar --resume, mantendo o mesmo --out.
```

`--dry-run` **permite chamadas pagas**, mas somente escreve staging. `--no-api`
é o modo sem chamadas. Mesmo sem `--dry-run`, esta CLI não escreve no banco.
Diretório existente exige `--resume`; nenhuma execução é sobrescrita silenciosamente.

Ordem de credenciais: variável indicada por `--api-key-env` (exclusiva), senão
`LLM_API_KEY`, senão `OPENAI_API_KEY`. Valores não entram em configuração, payload,
manifest ou logs. A autenticação fica somente no cabeçalho HTTP. Erros são
redigidos para remover a chave e dados de imagem eventualmente ecoados.

Configuração por `LLM_BASE_URL`, `LLM_MODEL` ou flags. Default de URL:
`https://api.openai.com/v1`. `--api-mode chat` usa `/chat/completions`;
`--api-mode responses` usa `/responses`, explicitamente. Outro provedor pode usar
`--provider nome --base-url URL --service-tier omit`, com preços explícitos para
permitir o controle de orçamento. Não se presume compatibilidade total.

**OpenAI usa exclusivamente Flex**, nos dois transportes. O cliente rejeita
`--service-tier omit` para OpenAI e não faz fallback para default/priority em 429,
timeout ou falta de capacidade. Timeout padrão: 900 segundos por tentativa,
limitado pelo tempo restante da execução. Veja [Flex Processing](https://developers.openai.com/api/docs/guides/flex-processing).

O default `original` é compatível com `gpt-5.4-mini`; modelos conhecidos sem esse
suporte são rejeitados localmente. Outros provedores/modelos são verificados pela
resposta HTTP: rejeição de `original` ou JSON Schema encerra aquela tarefa e fica
registrada, sem mudar silenciosamente o pedido. É possível escolher `high`,
`low`, `auto` ou `--structured-output json-object` explicitamente. Esta última
opção continua exigindo validação local completa. Referências:
[imagens](https://developers.openai.com/api/docs/guides/images-vision),
[modelo](https://developers.openai.com/api/docs/models/gpt-5.4-mini),
[Structured Outputs](https://developers.openai.com/api/docs/guides/structured-outputs).

## Etapas e reutilização

1. `sources.py`: seleciona páginas físicas, atribui IDs de blocos/linhas, conserva
   XML e offsets, prepara imagens e contexto. Sem seleção explícita, `--volume`
   começa pelos últimos oito arquivos (`--tail-pages`), em ordem decrescente.
2. `reading.py`: modelo retorna seções, entradas com referências aninhadas, regras
   e exclusões. Não recebe nem produz IDs de proveniência ou planilhas de cobertura.
   `alignment.py` localiza os textos no OCR e o adaptador monta o DTO interno.
   O banco é uma fonte de comparação, não a verdade editorial.
3. `validation.py`: schema, literais, spans, ownership, relações, referências,
   regras locais, cobertura e pendências. Nenhuma página de destino é inferida.
4. `staging.py`: payload canônico candidato, diff conservador e propostas de
   montagem entre fragmentos. Nunca usar importação `--replace` com esses arquivos
   parciais de página.
5. `runner.py`: coordenação de threads HTTP, orçamento, retries, checkpoints e
   persistência. Somente o coordenador escreve os artefatos.

O skill [.codex/skills/alphabetical-index-extractor/SKILL.md](../../../.codex/skills/alphabetical-index-extractor/SKILL.md),
seus contratos de saída/prompt e os seis documentos normativos foram usados como
especificação. As instruções de execução por agente não são executadas. Os hashes
da especificação consultada estão em
`schemas/alphabetical_multimodal_contract_sources.json`; `.codex` não precisa estar
acessível em runtime. Mudanças futuras no skill exigem revisão desse snapshot.
Documentos normativos em `docs/` são relidos e incluídos no fingerprint.

Foram reutilizados o parser de OCR para diagnóstico, o detector mecânico de
headings/notações, o catálogo bíblico, `canonical_ref_location` e os validadores
canônicos existentes. A pequena função de pareamento do skill foi portada para
`pairing.py`, com a mesma seleção por sufixo físico e preferência pelo PNG exato
do volume. Isso evita importar código de `.codex` em execução independente.

## DTO, imagens e proveniência

Schema enviado ao modelo: `schemas/alphabetical_reading.schema.json`, versão
`alphabetical-reading-v2`. São objetos fechados com campos obrigatórios e anuláveis,
entradas/subentradas aninhadas, referências, convenções e exclusões. O antigo
`alphabetical-multimodal-v1` continua como contrato interno do staging; a saída
canônica permanece compatível com o DB v8.

O prompt principal tem 179 palavras (1.343 caracteres). Os contratos normativos
continuam auditados por hash, mas não são concatenados ao prompt. Uma observação
curta por volume alerta para Petropolitana/Leo, Verona I/II, Antuérpia/Oxford ou
Lupareana A/B/C/D, sempre exigindo verificação de escopo. O XML aparece uma única
vez por página; inventário de IDs, offsets e hashes fica somente nos artefatos locais.

Python procura textos completos no OCR por correspondência exata, normalização
(reutilizada do projeto) e fuzzy conservador: score >= 0,94 e margem >= 0,08 para
outra ocorrência não sobreposta. Tokens numéricos/romanos devem ser preservados.
Referências são procuradas dentro da entrada ancorada, sem fuzzy numérico; `12`
não casa com parte de `125`. Texto repetido sem origem única permanece pendente.
Matches fuzzy exigem revisão. Texto não ancorado continua integral em `reading.json`,
sem origem artificial; `alignment.json` registra consultas, spans, scores e pendências.
O OCR original é conservado em `entry_raw`, `lemma_raw` e `ref_raw`; leituras visuais
propostas ficam separadas e ligadas à imagem enviada. Rastreabilidade visual não
significa confirmação humana da leitura.

`--reasoning-effort medium` é o padrão configurável. Chat recebe `reasoning_effort`;
Responses recebe `reasoning.effort`. Use `omit` explicitamente em provedores sem
suporte; não há fallback silencioso. Configuração e fingerprint registram o esforço.
Fonte: [Reasoning models](https://developers.openai.com/api/docs/guides/reasoning).

Pareamento físico usa exclusivamente o sufixo para achar o PNG irmão, nunca para
deduzir página impressa. Arquivo ausente ou empate não resolvido impede a tarefa.
São preservados SHA256, dimensões nativas e metadados de pareamento. Os atributos
OCR `bbox` deste corpus são aproximações geradas por LLM e **não são coordenadas
confiáveis**. São conservados somente como metadados de origem não verificados;
não orientam recortes, detecção de colunas ou comprovação de localização visual.
O nome interno `bbox_space=unverified_ocr_coordinates` não certifica medição.

`ocr-image-crops` envia a imagem integral e duas metades sobrepostas (0–55% e
45–100% da largura), sem redimensionar. São recortes medidos, **não uma detecção
automática das colunas históricas**. Cada recorte guarda coordenadas, transformação,
hash e imagem de origem. O provedor ainda pode redimensionar internamente.
Essas coordenadas `crop_box` são calculadas pelo Python a partir das dimensões reais
do PNG e são independentes do `bbox` do XML. Os testes verificam os pixels dos
recortes mesmo com `bbox` minúsculo, fora da imagem ou sem formato numérico.
Imagens/base64 não ficam nos logs; os PNG dos recortes são artefatos locais,
não destinados ao Git.

O OCR de ±1 arquivo acompanha a página por padrão. `--context-images auto` seleciona
as imagens vizinhas por indícios nas bordas: palavra partida, pontuação aberta,
início com possível continuação ou título editorial anterior. Cada decisão e motivo
ficam em `task.json`. São heurísticas, não confirmação de continuidade. Imagem de
contexto indisponível é registrada; a imagem principal ausente impede a tarefa.
Use `--context-images always|never` para controle explícito; a flag sem valor equivale
a `always`. `--neighbors 0` desliga o contexto.

Um bloco textual imediatamente antes de cada imagem identifica `PRIMARY PAGE`,
`PREVIOUS PAGE — CONTEXT ONLY`, `NEXT PAGE — CONTEXT ONLY`, ou declaração editorial;
recortes recebem `LEFT CROP`/`RIGHT CROP`, com volume e arquivo físico. São rótulos
do nosso prompt, não um campo especial da API. A documentação permite imagens
múltiplas na lista ordenada de conteúdo junto com texto:
[Images and vision](https://developers.openai.com/api/docs/guides/images-vision). Contexto não pode ser
extraído como conteúdo próprio da página principal. ORDO RERUM e outras fronteiras
são verificadas inclusive dentro de um bloco/arquivo.

Para o piloto, PL010/481 e 489 também recebem o OCR da declaração em 462;
PG110/662 e 664 recebem a declaração em 660. São contexto candidato: o modelo
precisa justificar a aplicabilidade à seção, sem herança global automática.

Uma referência `770, 9` possui página e linha separadas. Edição, tomo e série
permanecem campos distintos; herança exige regra explícita na seção correta.
Números ausentes, endpoints abertos e `ibid.` não são completados silenciosamente.
Mapas Antuérpia/Oxford vão para artefatos próprios com evidências; não são usados
para localizar destinos automaticamente. A normalização bíblica usa o catálogo
existente e preserva referências históricas não canônicas.

Todas as linhas primárias precisam de contabilidade. Ela é acompanhada da extensão
dos spans literais verificados e de resíduos. A porcentagem de linhas contabilizadas
não prova transcrição integral nem cobertura visual. A v2 calcula resíduos por
caractere, sinaliza números fora das referências estruturadas como heurística de
omissão e mantém cobertura visual como `not_inspected` até revisão. Não exige
que o modelo repita uma contabilidade linha a linha.

## Continuidade e expansão

A v2 devolve leading/trailing/both e gera continuações abertas (`stitch_pending`),
sem inventar contrapartes. O montador existente aceita confirmações recíprocas únicas,
entre colunas ou páginas adjacentes, geram uma proposta montada com ambos os textos
e referências de origem. Conflitos de namespace e reivindicações concorrentes
impedem a montagem. Ela não reatribui referências no DB nem transforma dois
fragmentos numéricos em uma referência adivinhada.

`fragment_requests/*.json` permite trabalhar apenas nas linhas do fragmento e
pequeno entorno, preservando os offsets originais:

```bash
python scripts/reextract_alphabetical_multimodal.py \
  --fragment-request data/index_reextraction/pilot_001/fragment_requests/ID.json \
  --mode ocr-image-crops --limit 1 --dry-run --out data/index_reextraction/fragment_001
```

O fac-símile integral continua disponível como contexto visual. Pedidos de expansão
de discovery ficam em `expansion_requests/*.json`, limitados a dois arquivos e
com hash da origem. Use `--expansion-request CAMINHO --out NOVA_EXECUCAO` para
segui-los explicitamente. O piloto não abre uma busca recursiva autônoma.

## Limites, custos e retomada

`--limit` conta novas tarefas de inferência; retries são tentativas HTTP adicionais,
registradas separadamente em `calls`. `--no-api` prepara toda a seleção, sem gastar
esse limite. Concorrência: threads de I/O, padrão 2, máximo 32. `--max-rps` limita
o despacho de todas as tentativas; 0 desliga o limite de taxa.

Retries limitados para 408/429/5xx e timeout/conexão, com backoff, jitter e
`Retry-After`. Recusa, JSON inválido, saída truncada e falha de validação não são
aceitos como extrações. Não há truncamento silencioso do OCR; pedidos acima de
45 MB são recusados localmente. A pipeline **não envia** `max_tokens`,
`max_completion_tokens` ou `max_output_tokens`. Permanecem os limites nativos do
provedor/modelo. A antiga flag `--max-output-tokens` foi removida.
`--reserve-output-tokens` (131072 por padrão) serve exclusivamente à estimativa de
orçamento antes do despacho: não limita a geração e não entra no payload HTTP.
Não foi comprovado que todas as 12 páginas resultem em extrações completas.

O coordenador reserva uma estimativa conservadora antes de despachar, incluindo
requisições em voo. Ao receber uso, substitui a reserva pelo custo reportado ou
estimado. Resultado sem custo/uso consome a reserva, exceto 429 Flex não cobrado.
Não é uma garantia de faturamento: depende dos preços e do uso informados pelo
provedor. Ao atingir tempo/custo, cessa o despacho e registra as chamadas em voo.

Para OpenAI direta `gpt-5.4-mini`, os preços Flex consultados em 2026-11-03 são
US$ 0,375/M entrada, 0,0375/M entrada em cache e 2,25/M saída. São **estimativas**
baseadas no uso retornado, não uma fatura. É possível substituir por preços CLI;
outros modelos/provedores exigem preços explícitos quando não conhecidos.
Fonte: [pricing](https://developers.openai.com/api/docs/pricing).

`reported_cost_usd`, `estimated_cost_usd_for_unreported_calls` e reservas de
resultados desconhecidos são campos separados. Modelo/tier solicitado e retornado
são registrados. Nunca se declara que custo estimado é custo cobrado.

Retomada exige fingerprint compatível de fontes, imagens, prompt, normas, schema,
modelo, detalhe, transporte e código; também confere o hash do arquivo de resposta.
Resultados válidos de transporte são revalidados localmente, inclusive os que
falharam no schema. Um diretório tem lock exclusivo para evitar dois coordenadores.

## Artefatos e diff

Na raiz: `manifest.json`, `schema.json`, `staging.schema.json`, `prompt.txt`, `summary.json`, histórico em
`invocations/`, `continuations.json`, pedidos de fragmentos/expansão e `crops/`.
Cada tarefa em `tasks/` contém:

- `task.json`: inventário, OCR XML, linhas, hashes e regiões enviadas.
- `request.preview.json` e `request_identity.json`: payload sem base64 e fingerprint.
- `attempt-*.json`, `response.json`, `checkpoint.json`: transporte, uso e retomada.
- `reading.json`, `alignment.json`: leitura do modelo e localização mecânica.
- `extraction.json`, `validation.json`, `result.json`: DTO interno e verificações.
- `canonical_candidate.json`, `canonical_report.json`: proposta canônica parcial.
- `db_snapshot.json`, `diff.json`, `editorial_rules.json`: comparação e convenções.

Exemplo real preparado: `PG113-0653-ocr-image-crops`, OCR
`teste/PG113/text/2f4397d9-e241-4525-8b50-7eec2130d78b-653.txt`, imagem
`teste/PG113/images/PG113-653.png`. O payload Chat tem `model`, `service_tier: flex`,
`reasoning_effort: medium`, mensagens system/user e `response_format.json_schema`
com `strict: true`, sem limite de tokens de saída. A mensagem user contém XML sem
IDs acrescentados pela pipeline, rótulos textuais e blocos `image_url` com
`detail: original`; os bytes só são materializados antes do HTTP.

O diff usa origem registrada e literais, sinalizando retenções, segmentações,
possíveis reatribuições, interpretações alteradas e material não observado.
Ausência na nova leitura nunca autoriza exclusão. Origem errada no banco pode
impedir comparação; isso permanece um conflito, não uma associação por nome.

## Revisão e integração posterior

`apply_alphabetical_reextraction_revision.py` é uma etapa separada. Ela prepara
um plano pendente e, após revisão explícita, grava uma **revisão paralela imutável**
na tabela `alphabetical_reextraction_revisions`, com transação, backup SQLite e
verificação de hashes/fontes/snapshot. Não substitui linhas canônicas existentes,
não altera resoluções e não descarta evidência Jev.

```bash
python scripts/apply_alphabetical_reextraction_revision.py \
  --prepare-review data/index_reextraction/pilot_001/tasks/DIRETORIO_DA_TAREFA \
  --plan data/index_reextraction/review.json
# Revisar; preencher approved=true, reviewer e reason no plano.
python scripts/apply_alphabetical_reextraction_revision.py \
  --apply data/index_reextraction/review.json \
  --backup data/index_reextraction/before_revision.sqlite
```

Consumidores atuais não passam a usar essa revisão automaticamente. A reconciliação
de uma revisão com entradas/resoluções antigas requer revisão editorial específica;
esse passo não é simulado como uma substituição segura de volume. O payload candidato
e os fragmentos montados fornecem a interface para os resolvedores existentes.

## Benchmark e testes

Execute os mesmos seletores em três diretórios independentes, mudando `--mode`
para `ocr-only`, `ocr-image` e `ocr-image-crops`. Depois:

```bash
python scripts/benchmark_alphabetical_multimodal.py \
  --run data/index_reextraction/pilot_ocr \
  --run data/index_reextraction/pilot_image \
  --run data/index_reextraction/pilot_crops \
  --out data/index_reextraction/benchmark.json
```

`tests/fixtures/multimodal_verification_v1.json` contém cinco entradas em quatro
escopos completos pequenos: Rastotza/Rhamble, Roma, ἐξαρχος e ἐξαθέσμως. OCR e
fac-símiles foram inspecionados pelo assistente; **anotação provisória, ainda sem
revisão humana independente**. Mede segmentação literal e atribuição/interpretação
de referências apenas nesses escopos. O relatório separa contagens, cobertura,
duplicação, concatenação, custo/latência e métricas anotadas. Não há precisão/recall
do piloto completo, nem valores inventados antes das respostas da API.

Testes unitários: `pytest -q tests/test_multimodal_reextraction.py tests/test_multimodal_reading.py`. Testes HTTP
de loopback são opt-in e devem ser executados no Native Lab MCP:

```text
env INDEX_MULTIMODAL_LOOPBACK=1 .venv/bin/python -m pytest -q \
  tests/test_multimodal_reextraction.py tests/test_multimodal_reading.py tests/test_multimodal_loopback.py
```

Cobrem DTO, pareamento, recortes, evidência, boundary real PG066/PG113, página/linha,
namespace, continuações, reparos visuais, benchmark, revisão com backup, transportes,
Flex/original, falhas, retries, concorrência, orçamento, cache e DB inalterado.
Nenhuma chamada paga foi executada para desenvolver ou testar esta pipeline.

Validação inicial v1 registrada em 2026-11-03: **145 testes passaram** na suíte focada
(43 novos e 102 existentes), incluindo loopback no Native Lab. Preparação real
das 12 páginas concluída nas três modalidades, com 0, 12 e 36 imagens enviáveis,
respectivamente; zero chamadas e zero alterações no DB. Artefatos locais:
`data/index_reextraction/pilot_v1_ocr_offline/`, `pilot_v1_image_offline/` e
`pilot_v1_offline/`. O relatório `data/index_reextraction/benchmark_offline_v1.json`
tem 36 linhas de preparação e não apresenta métricas de qualidade sem inferência.


## Diagnóstico do piloto pago e mudança para v2 (2026-11-03)

A auditoria offline de `pilot_001` confirmou oito respostas completas com falhas
de validação e quatro respostas truncadas em 32768 tokens. Seis das oito respostas
completas tinham zero referências estruturadas. Havia erros de IDs/quotes, mas
também conteúdo ausente: não bastava afrouxar o validador. As respostas pagas e
os checkpoints originais foram preservados. Nenhuma extração foi promovida.

Auditoria reproduzível (sempre use um diretório de saída novo):

```bash
python scripts/audit_multimodal_reextraction.py \
  --run data/index_reextraction/pilot_001 \
  --out data/index_reextraction/pilot_001_audit_v2
```

Resultado local: `data/index_reextraction/pilot_001_audit_v2/audit.json`, zero
chamadas e zero updates. As oito respostas ainda falham na validação; as quatro
incompletas não podem ser recuperadas pela simples revalidação. O diagnóstico
lista evidências inválidas, linhas omitidas e entradas numéricas sem referências.

Na preparação das mesmas 12 páginas em `pilot_v2_offline`, o texto das mensagens
user caiu de 2.550.833 para 308.592 caracteres somados; o prompt principal caiu de
47.855 para 1.343 caracteres por tarefa. Isso mede tamanho do pedido, não precisão.
Foram preparadas 47 imagens: 12 principais, 24 recortes e 11 vizinhas selecionadas
por heurística. Zero chamadas, zero erros de preparação, zero updates.

`successes` agora conta apenas `validated_staging`; `transport_successes` conta
respostas HTTP completas. `partial_extraction` distingue leitura com resíduos,
ambiguidades ou continuação pendente de extração completa no OCR. Mesmo staging
validado não comprova cobertura visual completa nem autoriza importação automática.

O fingerprint mudou. Para novas chamadas use um diretório v2, preservando
`pilot_001`; `--resume` não deve ser usado como meio de reaproveitar respostas
incompatíveis com outro schema. Para testar a nova leitura antes das 12 páginas:

```bash
python scripts/reextract_alphabetical_multimodal.py \
  --volume PG113 --page 653 --provider openai --model gpt-5.4-mini \
  --service-tier flex --reasoning-effort medium --image-detail original \
  --mode ocr-image-crops --limit 1 --workers 1 --max-cost-usd 2 \
  --dry-run --verbose --out data/index_reextraction/pg113_653_v2
```

Acrescente `--no-api` para preparar sem gastar créditos. Inspecione `reading.json`,
`alignment.json`, `validation.json` e `diff.json` antes de ampliar a campanha.
A seleção de imagens vizinhas continua heurística; sub-regiões no mesmo OCR sem
separação de linhas, conteúdo inteiramente omitido pelo OCR e ocorrências repetidas
podem exigir revisão. Na v2, continuações ficam abertas e geram pedidos de fragmentos;
não são montadas automaticamente só por serem vizinhas. Os artefatos antigos de
expansão continuam aceitos, mas o DTO enxuto não pede ao modelo um plano de expansão.
Não houve nova inferência paga durante esta alteração.

Validação v2: **162 testes passaram** na suíte focada, incluindo Chat/Responses
via servidor localhost no Native Lab MCP. Regressões cobrem payload sem teto de
saída, `medium`, ausência de IDs no texto enviado, rótulos de imagem, escolha de
vizinhas, fuzzy conservador, números parciais, referências omitidas, texto fora de
blocos, rejeição do schema antigo em novas chamadas e alinhamento das 16 referências
das cinco entradas anotadas do corpus. Isso valida a infraestrutura; não mede a
precisão da próxima inferência multimodal.

## Revalidação de PG113/653: limites de tokens literais (2026-11-03)

A execução real `pg113_653_v2` retornou JSON completo com 305 verbetes e 613
referências. O bloqueio imediato era uma inconsistência no Python: o alinhador
procurava tokens completos, mas o validador procurava substrings. Em
`Myrina, 8, 18.`, a referência `8` era contada também dentro de `18` e rejeitada
como ambígua. Foram encontrados dez casos semelhantes, inclusive `12` em `121`.

Alinhador e validador agora compartilham o mesmo padrão literal com limites
alfanuméricos. A busca usa o arquivo completo e restringe os resultados às linhas
citadas, preservando offsets absolutos. Repetições reais (`8, 8`) continuam ambíguas;
não há substituição ou aproximação de números. Erros de evidência agora identificam
o objeto responsável. O modo verbose mostra contagens, erros e caminho do resultado.

A ferramenta de auditoria passou a diagnosticar o DTO interno reconstruído da v2,
em vez de procurar arrays de entradas na raiz da resposta do modelo. A resposta paga,
seus hashes, os OCRs e as imagens são conferidos antes da revalidação.

Revalidação já executada, sem chamadas e sem alterações no SQLite:

```bash
python scripts/audit_multimodal_reextraction.py \
  --run data/index_reextraction/pg113_653_v2 \
  --out data/index_reextraction/pg113_653_v2_audit_001
```

Esse diretório já existe; para repetir a auditoria, escolha outro `--out`. O relatório
é `audit.json`; os detalhes ficam em `tasks/PG113-0653-ocr-image-crops/`.
Os artefatos originais foram preservados. Não é preciso repetir a chamada paga ou
usar `--resume` da CLI de inferência para aplicar essa correção local.

Resultado: `partial_extraction`, zero erros de evidência, payload canônico válido
com 305 verbetes e 613 referências, ainda sem autorização de importação. Rastotza,
Rhamble e Roma foram extraídos separadamente. Permanecem pendentes:

- O modelo escreveu `1213-1214`, enquanto o cabeçalho traz os números separados;
  a representação literal ainda precisa ser conciliada.
- Oito linhas residuais: `1213`, `1214` e separadores `N`, `O`, `P`, `R`, `S`, `T`.
- Seis registros de dúvida, alguns repetindo observações sobre Phrygia Minor,
  Phtiotis e Sabartæasphali; uma continuação proposta pelo modelo requer conferência.
- A cobertura visual completa não foi verificada independentemente.

Essas pendências não foram apagadas para forçar sucesso. Os 68.151 tokens de saída
reportados incluem 9.500 de reasoning; houve resposta completa, sem truncamento.
O custo de US$ 0,163636125 continua sendo estimativa baseada no uso, não custo
efetivamente retornado pelo provedor.

Verificação: **172 testes passaram**, incluindo loopback HTTP no Native Lab,
dez regressões de correspondência literal e replay offline. Os testes confirmam
que duplicatas reais continuam bloqueadas e que a auditoria preserva o banco e
os arquivos da chamada original.

## Fechamento mecânico e revisão visual de PG113/653 (2026-11-03)

`mechanical.py` acrescenta duas regras conservadoras ao adaptador, sem mudar o
prompt ou a resposta exigida da API:

- Dois números declarados pelo modelo como `1213-1214` podem ser recuperados como
  **dois rótulos impressos separados** quando ambos aparecem uma única vez, em linhas
  numéricas isoladas do mesmo bloco de cabeçalho e na mesma ordem. O valor literal
  preservado é `1213\n1214`, com dois spans. Isso não expande intervalos nem transforma
  esses números em referências de destino. Ausência, repetição ou ocorrência apenas
  no corpo do texto não satisfaz a regra.
- Uma letra isolada, ainda não atribuída, pode ser registrada como divisor alfabético
  quando as duas entradas seguintes do mesmo bloco/seção começam por essa letra.
  A regra não cria verbetes nem referências. Letras que também são números romanos
  ficam fora desse reconhecimento automático. Seções bíblicas e fronteiras conhecidas
  continuam protegidas. As evidências ficam em `alignment.json/mechanical_annotations`.

Na página real, sete anotações mecânicas contabilizaram os oito resíduos: os dois
números e os seis divisores `N`, `O`, `P`, `R`, `S`, `T`. Não restou texto OCR
alfanumérico sem atribuição. Isso não prova cobertura visual integral.

A inspeção do fac-símile produziu uma revisão explícita, separada da resposta paga:
`data/index_reextraction/reviews/pg113_653_v2/review.json`. Contém hashes de resposta,
OCR e imagem, recortes em pixels nativos e operações com valores anteriores esperados.
`review.py` só aceita anotações de incerteza/continuidade; não permite trocar números
de referências. A revisão é do assistente, **sem confirmação humana independente**.

Resultados da inspeção:

| Caso | Evidência e decisão |
|---|---|
| `Phrygia Minor,` | Entrada no meio da segunda coluna, sem localizador impresso; removida a falsa continuação de página. Mantida a ausência de referência como pendência editorial. |
| `Phtiotis, 23, 21.` | A grafia é compatível com o fac-símile. Removida a sugestão de modernizar/corrigir para `Phthiotis`; números preservados. |
| `Sabartæasphali, 107.` | Glifos degradados; dúvida de grafia mantida, sem correção silenciosa. |
| `Romani` | Checagem adicional indica possível leitura `65` no terceiro localizador, enquanto OCR/modelo trazem `63`. Registrada nova dúvida; nenhum número foi alterado. |

As observações duplicadas foram consolidadas nas respectivas entradas. O resultado
revisado preserva **305 verbetes e 613 referências**, sem continuações abertas e
sem resíduos de OCR, mas permanece `partial_extraction` devido a três pendências
editoriais reais. Payload canônico válido, `import_ready=false`, banco inalterado.

Auditoria revisada já gerada em
`data/index_reextraction/pg113_653_v2_reviewed_001/audit.json`:

```bash
python scripts/audit_multimodal_reextraction.py \
  --run data/index_reextraction/pg113_653_v2 \
  --review-file data/index_reextraction/reviews/pg113_653_v2/review.json \
  --out data/index_reextraction/pg113_653_v2_reviewed_001
```

Escolha outro `--out` se repetir o comando. `original_reading.json` e
`visual_review.json` preservam a decisão anterior e a justificativa; `reading.json`
contém a derivação revisada. Os arquivos da chamada paga não foram alterados.

### Amostra visual

Seleção reproduzível: `sorted(random.Random(42).sample(range(305), 12))`.
Os 12 verbetes e suas 19 referências foram conferidos nos recortes e concordam
com a leitura visual. A checagem adicional de Rastotza, Rhamble, Roma e Patzinacitæ
confirmou separação e listas; Romani revelou a dúvida numérica acima.
O registro completo está em
`data/index_reextraction/reviews/pg113_653_v2/sample.json`, junto dos recortes.
Isso é uma amostra de conferência, não uma estimativa de recall da página, nem
ground truth humano independente. Imagens e recortes não devem ser versionados.

### Próximas 11 páginas

Foi acrescentado `--exclude-page VOLUME:PHYSICAL` (repetível) para evitar pagar
novamente pela página já examinada. Preparação offline concluída em
`data/index_reextraction/pilot_v2_remaining11_prepare/`: 11 tarefas, 44 imagens
contando recortes/contexto, nenhum erro, nenhuma chamada ou alteração no DB.

Quando o usuário decidir executar a inferência:

```bash
python scripts/reextract_alphabetical_multimodal.py \
  --pilot problematic-12 --exclude-page PG113:653 \
  --provider openai --model gpt-5.4-mini \
  --service-tier flex --reasoning-effort medium \
  --image-detail original --mode ocr-image-crops \
  --limit 11 --workers 2 --max-cost-usd 2 \
  --dry-run --verbose --out data/index_reextraction/pilot_v2_remaining11_001
```

O orçamento pode interromper o despacho antes de completar as 11 tarefas.
Não executar Jev ou reconciliar o banco principal automaticamente: os diffs desta
página ainda incluem reatribuições e correspondências ambíguas que precisam ser
revisadas. As propostas não equivalem a correções aprovadas.

Verificação desta etapa: **187 testes passaram**, incluindo o servidor HTTP de
loopback no Native Lab MCP. Foram acrescentadas regressões para cabeçalhos separados,
divisores alfabéticos, recusa de rótulos sem evidência, revisões com hashes obsoletos,
preservação da resposta original, bloqueio de alterações numéricas e exclusão da
página já examinada do piloto.

### Revisão das respostas das 11 páginas restantes

Após a execução do usuário, as respostas foram reprocessadas offline. Foram
corrigidos alinhamento entre blocos XML, contabilidade de cabeçalhos e duplicações
inteiramente idênticas; os conflitos editoriais continuam bloqueados. A auditoria
terminou com nove falhas de validação e duas extrações parciais, sem chamadas novas
ou alterações no banco. Foram executados 195 testes, incluindo loopback no Native Lab.

O [diagnóstico por página](../../historico/2026/multimodal/alphabetical_multimodal_remaining11_review.md) registra
os motivos, contagens, correções e próximos passos. Para revalidar respostas pagas
após mudanças de código, usar `audit_multimodal_reextraction.py`; o fingerprint do
executor inclui o código e `--resume` não garante reaproveitamento após essas mudanças.

### Replay de PG066/903–904

O [relatório de PG066](../../historico/2026/multimodal/alphabetical_multimodal_pg066_review.md) documenta a correção
da perda de offsets entre alinhador e validador, o parsing conservador de listas
literais de páginas e a redução dos erros exibidos no terminal. As duas respostas
salvas passaram às validações estrutural e canônica, permanecendo parciais; foram
executados 209 testes, sem novas chamadas pagas ou mutação do banco.

### PG127, PO022 e ampliação de PG113

O [relatório das seis páginas seguintes](../../historico/2026/multimodal/alphabetical_multimodal_next_volumes_review.md)
documenta as correções de subscritos, contexto de regras e lemas herdados. Após
replay offline, cinco páginas estão parciais e PG127/750 permanece bloqueada por
hierarquia conflitante. Foram executados 222 testes, sem novas chamadas pagas
ou alterações no SQLite.
