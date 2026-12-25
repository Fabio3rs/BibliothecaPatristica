# Encaixe do Jev na pipeline de índices

Avaliação e implementação em 2026-11-04. Integração opcional implementada;
não foi executada inferência paga nem aplicada resolução em dados de produção.
Inspeção somente leitura do código e dos artefatos de PL020; nenhuma chamada
de inferência ou alteração dos bancos. A execução em andamento foi preservada.

## Ponto de integração

Fluxo proposto:

```text
discover → extract → locate → semantic-check (Jev) → verify (exceções) → assemble
                         ↑
             convenção editorial validada por seção
```

`locate_stage`, em `tools/indexing/alphabetical_analysis_pipeline.py`, produz
candidatos, evidências e decisões determinísticas. `verify_stage` carrega os
itens `pending` e `ambiguous` e monta lotes de 40 para o agente. Portanto, o
novo estágio deve terminar **antes dessa seleção e do fingerprint de verify**.
`assemble_stage` continua responsável pela validação final e importação.

Hoje `build_deterministic_locator_results`, em
`tools/indexing/alphabetical_compact_pipeline.py`, exige uma combinação de
evidência de localização e evidência de conteúdo. O Jev pode fornecer a segunda
quando a busca literal falha. Ele não comprova edição, paginação, obra ou
atribuição correta da referência ao lema.

Nem toda operação atual de `locate` é mecânica: há reparos excepcionais de
tabelas bíblicas que podem chamar o agente. A integração proposta não transforma
essas operações em classificação semântica.

## Pré-condição revelada pelo PL020

Snapshot: `data/alphabetical_jev_stage_review_20261104/assessment.json`.
O relatório guarda hashes das fontes consultadas; a comparação individual está
em `candidate_comparison.jsonl` no mesmo diretório.

| Classificação do snapshot de locate | Referências |
|---|---:|
| Total | 1.238 |
| Resolvidas deterministicamente | 18 |
| Pendentes | 1.220 |
| Pendentes com um melhor candidato de pontuação ≥ 0,9 e evidência numérica | 731 |
| Pendentes sem esse melhor candidato único | 386 |
| Intervalos ou outros tipos de localizador | 103 |

Os 731 casos **não são uma fila pronta para promoção via Jev**. Comparando-os
com propostas já salvas pelo agente, 395 apontam para outro arquivo, 173 estão
ambíguos e 163 não têm resultado salvo. Nenhum dos resultados resolvidos dessa
comparação coincide com o melhor candidato mecânico. As propostas do agente
não são um gabarito independente; a divergência exige auditoria editorial.

Exemplo: `PL020:gaudentii:entry:0001::ref:000001`, “Adulari divitibus”, referência
extraída `506`. O localizador favorece o físico 258 com 0,9999, cabeçalho 505–506
e vizinhos coerentes. Em `locator-0001_result.json`, o agente registra que esse
arquivo pertence a outra obra, que a passagem está no físico 468 e que a imagem
do índice apresenta `306`. Esta avaliação não reconfirmou visualmente essa
leitura: ela é uma evidência registrada pelo agente que precisa de revisão.
Um SIM do Jev no físico 468 não autoriza sozinho corrigir `506` para `306`.

A sequência de vizinhos confirma uma numeração, mas não que seja a numeração
citada pelo índice. É necessário validar a convenção por seção e aproveitar
mapas editoriais comprovados, evitando redescobrir a mesma convenção para cada
referência. No PL124, referências de dia/mês também exigem tratamento próprio;
não devem entrar como números de página.

## Encaminhamento por caso

| Situação | Encaminhamento |
|---|---|
| Arquivo único, obra/edição compatíveis, origem íntegra; falta correspondência literal | Jev com entrada original e OCR completo |
| Pequena janela sustentada por mapa editorial | Deepscan de todos os arquivos da janela, com revisão das alternativas |
| Vários positivos ou janela incompleta | Manter pendência; não escolher simplesmente o maior score |
| Paginação desconhecida, lema agrupado, referência possivelmente corrompida | Reparação editorial/mecânica antes do Jev |
| NÃO, proximidade do limiar, erro HTTP ou limite de orçamento | Preservar pendência para revisão; não declarar OCR irrecuperável |
| SIM sem pendências, localização comprovada e evidências atuais | Registrar decisão auditável no staging antes de verify |

Mesmo um único positivo em uma janela não comprova automaticamente a identidade
da referência impressa. O script de deepscan atual mantém promoção desabilitada.
Intervalos não podem ser declarados integralmente verificados lendo apenas seu
primeiro arquivo. O Jev avalia presença temática no arquivo, não precisão de
linha, coluna ou parágrafo.

## Reutilização e adaptações necessárias

1. Reutilizar o payload de uma pergunta `topic_present` de
   `scripts/validate_index_jev.py`, o cliente `jev_gateway_http.py` e o coordenador
   `jev_gateway_pool.py`: orçamento, concorrência, retries limitados e logs.
   Recuperar a entrada completa no staging; `entry_excerpt` não substitui
   `entry_raw`. Enviar o OCR inteiro, sem truncamento silencioso.
2. Criar adaptador para `analysis_occurrences` e `analysis_locator_candidates`.
   O validador Jev atual seleciona referências do banco principal e depende de
   `ref_id`; novas extrações ainda não possuem esse identificador canônico.
   Usar identidade de staging `(volume_id, entry_key, ref_order)`.
3. Validar edição/obra/seção e evidências de localização, deduplicar arquivos,
   excluir páginas do próprio índice e verificar hashes antes de enviar.
   Não substituir essas verificações pelo score do helper.
4. Persistir avaliações semânticas separadamente, com hash do payload, OCR,
   fonte do índice, modelo e instrução. Reaproveitar cache somente com identidade
   e conteúdo compatíveis. Não fabricar IDs canônicos para reutilizar logs.
5. Separar `topic_probability` da confiança na localização. Atualmente
   `store_locator_results` copia `confidence` para `target_probability`; copiar
   a probabilidade Jev ali seria incorreto. Adaptar o contrato para preservar
   a evidência mecânica e a avaliação semântica com seus significados próprios.
6. Registrar o estágio, checkpoints e invalidação de fingerprints. Somente o
   coordenador grava decisões no banco de análise; `assemble` importa no banco
   principal. Não reutilizar diretamente o `ResolutionWriter` canônico nesta
   etapa anterior à importação.

## Primeiro experimento recomendado

Após concluir a execução atual, auditar as convenções e reaproveitar seus
achados para construir mapas por seção. Selecionar até 20 pares com localização
documentada, incluindo índices analíticos sem coincidência literal e controles
revisados. Rodar primeiro em inspeção, comparar decisões com revisão humana e
medir quantos casos realmente dispensariam o agente. Só então habilitar a
gravação das decisões aprovadas no staging.

Não inserir decisões na execução de `verify` já iniciada: seus lotes e
fingerprints foram congelados, e resultados posteriores poderiam sobrescrever
ou conflitar com essas decisões. Esta revisão não estimou economia de tempo ou
acurácia futura sem esse experimento.

## Implementação e comandos

O módulo `tools/indexing/alphabetical_semantic_check.py` implementa a seleção,
checagem de mapas revisados, cache, execução HTTP e promoção no staging.
`scripts/run_alphabetical_index_extraction.py` oferece `semantic-check` isolado
e `--with-jev` em `run` ou `verify`. O estágio não executa agentes.

Para inspecionar sem credencial, sem HTTP e sem escrever no SQLite:

```bash
python scripts/run_alphabetical_index_extraction.py semantic-check \
  --volume-id PL020 --jev-no-api --jev-limit 20 \
  --jev-include-payload \
  --intermediate-root data/alphabetical_jev_inspection
```

Sem mapa revisado, este comando lista os bloqueios e gera um
`location_map_draft.json`; não envia candidatos baseados apenas no score do
localizador. Na inspeção real de PL020, houve 1.039 bloqueios por escopo editorial,
41 por origem não única, 37 por entrada que exige revisão, 103 por tipo de
referência não suportado nesta primeira versão e 18 resoluções já preservadas.
Nenhuma chamada foi feita. Esses números são um snapshot, não um inventário
permanente.

O mapa usa `schema_version: reviewed-editorial-map-v1`. Cada seção contém:

- `volume_id`, `section_key` e `section_sha256` do objeto editorial atual;
- `work`, `edition`, `reviewer`, `reviewed` e `evidence` da convenção;
- `mappings`: coordenada editorial literal normalizada (`coordinate`, string),
  arquivo físico (`file`), `target_sha256`, `verified` e `evidence` do mapeamento.

Cada evidência contém `file`, `sha256` e `quote`: trecho identificável de pelo
menos oito caracteres, único no OCR após normalizar espaços. Todos os arquivos
devem pertencer ao diretório de texto do volume. O rascunho deixa `reviewed` e
`verified` falsos e as evidências vazias: **não basta trocar essas flags em lote**.
As relações precisam ser revisadas contra as fontes. O mapa pode substituir um
candidato mecânico incorreto, mas não modifica o lema ou a referência impressa.
Conflitos editoriais já marcados pelo agente continuam bloqueados.

Depois de preparar `data/editorial_maps/reviewed.json`, a inspeção com payloads é:

```bash
python scripts/run_alphabetical_index_extraction.py semantic-check \
  --volume-id PL020 --jev-location-map data/editorial_maps/reviewed.json \
  --jev-no-api --jev-include-payload --jev-limit 20 \
  --intermediate-root data/alphabetical_jev_inspection
```

Para avaliar sem promover, remover somente `--jev-no-api`. A credencial é lida
exclusivamente de `AI_GATEWAY_API_KEY`. O padrão é 20 tentativas, quatro workers,
US$ 0,05 e 1.800 segundos. `--jev-apply` habilita a promoção dos positivos sem
pendências no **banco de análise**, com backup SQLite anterior à primeira
aplicação e transações por referência. O banco principal continua sendo escrito
somente pelo `assemble` existente.

Exemplo de execução integrada, após encerrar qualquer execução concorrente do
mesmo volume e revisar o mapa:

```bash
python scripts/run_alphabetical_index_extraction.py run \
  --all-volumes --blob 'PL020,PL124' \
  --model gpt-6-astra --use-json --verbose --workers 1 \
  --with-jev --jev-apply --jev-workers 16 \
  --jev-limit 5000 --jev-max-cost-usd 1 --jev-max-seconds 7200 \
  --jev-location-map data/editorial_maps/reviewed.json \
  --output-dir data/alphabetical_cli_missing_20261104/payloads \
  --intermediate-root data/alphabetical_cli_missing_20261104/intermediate \
  --log-dir data/alphabetical_cli_missing_20261104/logs
```

`--workers` controla apenas Codex; `--jev-workers` controla apenas o pool HTTP.
O orçamento Jev é compartilhado entre os volumes da mesma invocação e inclui
retries. O prazo começa na primeira chamada nova ao Jev e continua correndo
durante os estágios posteriores. Custo e prazo interrompem novos despachos;
chamadas em voo são drenadas, podendo ultrapassar o custo em até um lote de
workers. Custo ausente interrompe o envio. Exceções restantes seguem para
`verify`; seu consumo não entra no orçamento Jev. Sem `--jev-apply`, resultados
são apenas inspecionados e fornecidos como pistas ao agente.
Interrupção pelo usuário e erros de autenticação/autorização/faturamento param
a sequência antes de iniciar `verify`.

Também é possível usar `verify --with-jev ...` para executar a nova passagem
antes de retomar a verificação. O comando isolado `semantic-check` não exige
que Codex esteja instalado e não inicia outros estágios.

## Persistência, retomada e integridade

Cada execução grava em `<intermediate-root>/<volume>/semantic-check/<run_id>/`:
`manifest.json`, `location_map_draft.json`, `evaluations.jsonl`, `summary.json`
e, quando aplicável, `before-apply.sqlite`. `--jev-include-payload` é a opção
explícita para incluir OCR integral nos logs; em inspeção também cria arquivos
`payload-XXXX.json`. Logs normais contêm amostra de 400 caracteres.

As tabelas adicionais `analysis_semantic_runs` e
`analysis_semantic_evaluations` guardam auditoria e cache. São criadas somente
na execução que não usa `--jev-no-api`. A integração é um subestágio opcional com
checkpoints próprios: os CHECKs das cinco etapas existentes não foram
reconstruídos, evitando migração de tabelas usadas pela execução em andamento.
`status` mostra a última execução em `last_semantic_check` (registro histórico).

O cache é automático, inclusive para NÃO, e exige fingerprint de identidade,
fontes, mapeamento, modelo, instrução, payload e política de decisão. Não depende
dos IDs do banco canônico. `--force` e `--skip-fingerprint` não dispensam as
checagens Jev. Antes da aplicação, entrada, mapa e fontes são relidos. Antes de
`verify`/`assemble`, mesmo com checkpoint reutilizado, decisões Jev são checadas
contra a identidade e os hashes atuais; alterações exigem nova localização.

`target_probability` e `target_file_probability` ficam nulos nas novas decisões
Jev. A probabilidade temática permanece em `semantic_validation` e na evidência
`jev_topic_present`, inclusive no payload canônico. O agente recebe resultados
negativos/incertos atuais em `semantic_checks`, com aviso de que não provam
paginação nem ausência temática. As resoluções anteriores são preservadas.

Uma trava de arquivo POSIX compartilhada por `discover`, `extract`, `locate`,
`semantic-check`, `verify` e `assemble` impede etapas concorrentes no mesmo
banco/volume. O caminho do banco é resolvido antes de derivar a trava, impedindo
que aliases relativos ou symlinks contornem a exclusão. Etapas
marcadas como `running` impedem inferência/aplicação concorrente; inspeção somente
leitura continua permitida. Não executar deliberadamente outro estágio do mesmo
volume em paralelo.

## Conferência do body e testes

Body real salvo, sem chamada de API:
`data/alphabetical_jev_stage_review_20261104/payload_inspection/PL020_adulterium_59_physical181.body.json`.
`checks.json` no mesmo diretório registra os hashes e as verificações.

A entrada é “Adulterium”, referência `59`, origem física 599. O `state` contém
exatamente o OCR integral do físico 181, **6.394 caracteres**, sem recorte ou
remoção do corpo. Há uma única pergunta `topic_present`, `type: boolean`.
A instrução pede presença temática, aceita discussão e paráfrases, não exige
coincidência literal e não presume que o mapeamento esteja correto. O texto
contém “excepta causa fornicationis uxorem non licere dimitti”, contexto pertinente
ao verbete. Esta inspeção confirma a montagem e coerência da pergunta; não é
uma nova aprovação independente da numeração histórica nem uma medição de
acurácia do Jev.

Testes sem API paga cobrem seleção, escopo incorreto apesar de score 0,9999,
hashes, origem, intervalos, payload integral, segredo fora dos logs, cache,
alterações durante a chamada, promoção transacional, backup, probabilidade
separada, passagem sem agentes e concorrência independente. Os testes HTTP reais
usam servidor falso em loopback via NativeLab MCP e o pool de processos existente.

Resultado local: **175 testes Python passaram**, incluindo a integração e as
regressões de extração, montagem, runner e Jev. **14 testes HTTP/pool passaram no
NativeLab**, com validação do header Bearer, body, retries e limites. Total: 189.

Limitações: esta versão automatiza somente coordenadas editoriais únicas de
página/coluna com mapa revisado. Não amplia janelas, resolve datas de PL124,
corrige OCR ou fabrica mapas a partir de resultados não revisados do agente.
O deepscan continua separado. Precisão e calibração do modelo continuam exigindo
avaliação com material revisado.

## Revisão posterior da implementação — 2026-11-04

Foram reproduzidos com testes e corrigidos os seguintes defeitos:

| Defeito | Correção e motivo |
|---|---|
| `quote: null` ou `sha256: null` desabilitava parte da verificação de evidência | Evidências revisadas exigem caminho, SHA256 hexadecimal e trecho textual não vazio; valores inválidos bloqueiam o envio |
| `I, 101`, `Leo 101` e `101 seqq.` podiam usar o mapa simples de `101` | Esta versão aceita apenas uma coordenada simples compatível; qualificadores, linhas e intervalos implícitos exigem mapeamento específico |
| A trava Jev não excluía o início simultâneo de `verify`/outros estágios | Todas as etapas mutantes passaram a compartilhar a trava por banco/volume |
| Replay do cache substituía tentativas, tokens e custos originais por um registro sem chamadas | A observação original ficou imutável no cache; o novo JSONL registra a reutilização separadamente |
| Diferenças de formatação de JSON no SQLite invalidavam decisões idênticas | Identidade calculada sobre os objetos JSON, não sobre indentação ou ordem das chaves |
| Revogar um mapa após a aplicação não bloqueava `assemble` | A decisão registra o caminho do mapa; revalidação da seção e do mapeamento relevante ocorre antes de reutilizar/importar, inclusive com `--skip-fingerprint` |
| Flags derivadas de decisão/revisão eram copiadas do cache | SIM/NÃO e revisão são recalculados a partir da probabilidade válida e da política atual |
| Remover o arquivo do mapa durante uma chamada abortava a gravação do resultado | A avaliação e seu custo são preservados no log, com falha de aplicação e nenhuma promoção |

As conexões de inspeção agora são explicitamente fechadas. Corrigiu-se também
um teste instável: uma conexão de fixture ainda aberta podia fazer checkpoint
do WAL durante a comparação binária do banco, sem que a inspeção tivesse
efetuado uma escrita lógica.

O contrato de avaliação passou a `staging-jev-v2`; o formato do mapa permanece
`reviewed-editorial-map-v1`. Respostas antigas não são promovidas sob o contrato
novo sem nova preparação/validação. Não foram reprocessados resultados pagos
nem alterados bancos de produção durante a revisão. Processos que já estavam
rodando com o código anterior não recebem retroativamente a nova trava: as
proteções novas valem para as próximas invocações.

Validação após as correções: **188 testes locais + 14 testes HTTP/pool no
NativeLab MCP = 202 testes passando**, além de compilação Python e checagem de
whitespace do diff. Os novos testes reproduziram os defeitos antes da correção.
