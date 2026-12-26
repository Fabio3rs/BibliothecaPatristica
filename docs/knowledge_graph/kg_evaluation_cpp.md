# Avaliação de extrações em C++23

A [CLI kg-evaluate](../../tools/ocr/cli/kg-evaluate.cpp) lê um [lote do kg-batch](kg_batch_cpp.md) em SQLite, sem rede e sem alterar o histórico. Produz uma linha JSON por configuração. Execute da raiz do projeto.

```bash
db="$HOME/kg-experimentos.sqlite3"
./tools/ocr/cli/kg-evaluate.cpp "$db" --batch piloto
./tools/ocr/cli/kg-evaluate.cpp "$db" --batch piloto --reference referencia.jsonl
```

Cada configuração reúne modelo, provedor, URL, parâmetros de geração, variante de prompt, uso de estrutura e algoritmo de preparação. O relatório considera o estado atual de cada tarefa. Tentativas substituídas continuam disponíveis em `kg-runs`. O código 0 indica leitura concluída, inclusive em lote parcial. O código 2 indica erro de entrada ou leitura.

## Interpretar os resultados

Confira primeiro `statuses`, `jobs`, `cached` e `eligible_pages`. Para evidências e conceitos, entram as respostas `valid` ou `review` com estrutura válida. Isso permite medir citações rejeitadas. Respostas truncadas, tarefas pendentes e falhas aparecem nos estados. Um denominador zero produz `null`.

| Campo | Medida |
|---|---|
| `evidence.accepted_fraction` | Fração das citações aceitas pelo validador local, incluindo segmentos de resumo. `methods` discrimina as formas de localização. |
| `concepts.with_ocr_fraction` | Fração dos conceitos com pelo menos uma evidência aceita em bloco OCR. |
| `concepts.redundancy` | Ocorrências repetidas de um rótulo na mesma página divididas pelo total de conceitos. A primeira ocorrência fica fora do numerador. |
| `union_coverage` | Rótulos únicos com citação aceita no OCR encontrados pela configuração, divididos pela união desses rótulos em todas as configurações. |
| `reference_coverage` | Fração dos rótulos de referência encontrados com citação aceita no OCR. Requer `--reference`. |
| `prompt_tokens`, `completion_tokens` | Total, média e número de amostras informadas pelo provedor. |
| `latency_ms` | Mediana e número de amostras do tempo local de envio e validação, incluindo novas tentativas HTTP. |

As métricas de consumo e tempo excluem acertos de cache e valores ausentes. Uma contagem explícita de zero é uma amostra. Os totais dizem respeito aos resultados disponíveis e podem divergir da cobrança do provedor.

A cobertura usa apenas páginas elegíveis em todas as configurações, identificadas por volume, número e SHA-256 da fonte. O avaliador soma acertos e denominadores por página antes da divisão. Confira `pages`, `hits` e `expected` para saber quantas páginas e rótulos contribuíram. As demais métricas de qualidade usam as páginas elegíveis de cada configuração.

**A cobertura da união é relativa ao lote.** Se todas as configurações omitirem o mesmo conceito, a união também o omitirá. Uma única configuração com rótulos citados alcança 100% por construção. O avaliador normaliza caixa, Unicode e espaços, preservando acentos. Sinônimos e traduções podem contar como rótulos distintos. Localizar uma citação no OCR não comprova que ela sustenta o significado proposto.

## Referência humana opcional

Use um objeto JSON por linha com `volume`, `page` e `source_sha256` copiados da página estrutural. Preencha `labels` com rótulos revisados. Exemplo ilustrativo para PG026, página 72.

```json
{"volume":"PG026","page":72,"source_sha256":"8dec2c7de0d5d69f57fdc6a843d791c41ce5f34cb9d9e4ee66a1a34619f0031f","labels":["Permanência","Perecimento"]}
```

A referência pode cobrir um subconjunto das páginas. Uma página duplicada, lista vazia ou ausência de qualquer página comparável gera erro. Para testar localmente, execute `./tools/ocr/tests/kg-evaluation.cpp`.

## Comparar pareceres

Ao receber o nome de um [lote de revisões](kg_batch_cpp.md#revisar-um-lote-com-vários-modelos), a CLI identifica automaticamente o tipo de tarefa.

```bash
./tools/ocr/cli/kg-evaluate.cpp "$db" --batch pareceres
```

Cada linha associa `configuration` (extrator, variante, estrutura e parâmetros) a `judge` (revisor e parâmetros) e indica o lote de extrações em `source_batch`. Use `--reference` somente na avaliação do lote de extrações.

| Campo | Interpretação |
|---|---|
| `jobs`, `statuses`, `cached` | Tarefas desta combinação, estados atuais e acertos de cache |
| `eligible_judgments` | Pareceres completos, com contrato válido e estado `valid` ou `review` |
| `approved`, `approved_fraction` | Aprovações e sua fração entre os pareceres elegíveis |
| `items`, `links` | Contagens por veredito, total e fração com suporte integral para itens e vínculos, respectivamente |
| `relevance` | Distribuição de relevância dos conceitos e argumentos avaliados |
| `latency_ms`, `prompt_tokens`, `completion_tokens` | Tempo e consumo do revisor, excluindo acertos de cache |

Uma crítica válida conta no denominador mesmo quando aponta contradição. Pareceres incompletos ou malformados aparecem nos estados e ficam fora das frações semânticas. Sem amostras, as frações são `null`. Confira os denominadores antes de comparar revisores, pois uma falha pode deixar conjuntos de páginas diferentes. Os vereditos são estimativas dos modelos e dependem dos [critérios do juiz](kg_judge_cpp.md#interpretar-o-parecer).
