# Identificação mecânica de regiões editoriais

Atualização: a versão atual é `editorial-regions-v2`; a execução integral final
desta rodada está em `editorial_regions_all_v2_002`. A descrição e os resultados
v1 abaixo permanecem como histórico; ver a seção v2 ao final para continuidade,
cache e limitações atuais.

Implementação experimental `editorial-regions-v1`, de 2026-11-05, em
`tools/indexing/editorial_regions_experiment.py`, executável pela CLI
`scripts/identify_editorial_regions.py`. Usa somente OCR existente; não chama
modelos, não executa agentes, não recorta imagens e não modifica fontes ou
o banco de índices. Reutiliza o leitor de blocos do scanner editorial,
pareamento de arquivos físicos, escrita JSONL e proteção do SQLite experimental.

## O que identifica

Classifica sinais separadamente: título interno candidato, cabeçalho corrente,
apontamento de catálogo, menção em prosa/nota e título paralelo adjacente.
Classifica regiões como índices lexicais, de autores, temáticos, onomásticos,
bíblicos, concordâncias, catálogos, capitula, argumentos/resumos e fechamento.
Títulos genéricos permanecem `index_unspecified`.

Cada linha de conteúdo XML recebe span `[início, fim)` em caracteres Python do
arquivo original decodificado em UTF-8, quote literal, bloco, tipo, seção
candidata e SHA256 da fonte em bytes. Entidades XML e CRLF não mudam os offsets.
Uma seção agrupa múltiplos spans e arquivos. Bbox do OCR não é usado.

A continuidade somente atravessa arquivos consecutivos selecionados e lidos.
Lacunas físicas, fontes ambíguas, erros e ausência de blocos interrompem o
estado. Um cabeçalho corrente `ORDO RERUM` não encerra o índice; o título
interno pode iniciar outra região no mesmo bloco/arquivo. Alguns OCRs marcam
catálogos internos como `rodape`, caso tratado sem transformar todo rodapé em
conteúdo de índice.

Declarações explícitas como `Numerales ... editionis Sylburgianae` ou
`Revocatur ... numeros ... crassioribus` são registradas com evidência literal
e escopo candidato. Não há mapa automático de destinos. Declarações genéricas
mantêm edição desconhecida; as sem vínculo ficam `scope_unassigned`. Uma regra
numérica em um título de grupo não é automaticamente herdada por todas as
subseções: essa extensão ainda exige evidência.

`pipeline_hint` é orientação experimental, não substitui a taxonomia normativa,
as quatro dimensões do contrato ou a validação de importação. Catálogos e
resumos são material geral; não são novos verbetes da pipeline alfabética.

## Execução

Uma página com vizinhos, sem leitura da cauda inteira:

```bash
python scripts/identify_editorial_regions.py \
  --page PG100:777 --tail-pages 0 --context-pages 1 \
  --workers 2 --out data/index_entry_parser/regions_pg100_next
```

Reprodução da rodada dos oito volumes auditados:

```bash
python scripts/identify_editorial_regions.py \
  --sample-manifest data/index_entry_parser/discovery_review_seed42_001/sample.json \
  --tail-pages 24 --expand-before 100 \
  --page PG059:474 --page PG059:476 \
  --page PG125:647 --page PG106:689 \
  --workers 8 \
  --out data/index_entry_parser/editorial_regions_next
```

`--volume` e `--page VOLUME:PHYSICAL` são repetíveis. `--sample-manifest` lê
a lista `selected` do sorteio existente. `--expand-before N` acrescenta N
posições anteriores ao menor arquivo selecionado de cada volume; não preenche
automaticamente todas as lacunas entre janelas distantes. A cauda usa os últimos
N arquivos disponíveis. Não há seleção implícita do corpus inteiro.

Para selecionar explicitamente todos os volumes e todos os arquivos físicos:

```bash
python scripts/identify_editorial_regions.py \
  --all-volumes --all-pages --workers 20 --executor process --verbose \
  --out data/index_entry_parser/editorial_regions_all_next
```

`--all-pages` substitui as janelas limitadas e percorre todas as posições com
uma única fonte OCR disponível. `--all-volumes` inclui diretórios PG/PL/PO e
partes, como `PG086.01`. Fontes ambíguas continuam excluídas e registradas.
O executor por processos permite paralelismo também no parsing Python. Cada
volume conserva sua ordem física; há no máximo N tarefas de volume em voo.
Os resultados são gravados e confirmados no SQLite por volume, liberando sua
memória antes de acumular o corpus inteiro. A ordem dos volumes nos JSONL depende
da conclusão dos workers; a ordenação dentro de cada volume é preservada.

`progress.json` e as mensagens `--verbose` registram o avanço. A v1 não tinha
retomada. A v2 reutiliza sinais locais com `--resume` e `--cache-dir`, sempre
reconstruindo regiões numa pasta nova. Pastas com resultados parciais continuam
recusadas, evitando sobrescrita acidental. Não é retomada por append do JSONL.

**Esta expansão é fixa e limitada, não descoberta adaptativa completa.** As
páginas extras PG059/474, PG125/647 e PG106/689 vêm da auditoria anterior;
o programa ainda não seguiu sozinho os números editoriais dos catálogos.

## Persistência

Por padrão, escreve em `data/index_entry_parser/editorial_regions.sqlite`,
com WAL e tabelas `editorial_region_runs` e `editorial_region_pages`. A proteção
compartilhada rejeita o caminho do banco de origem, aliases e SQLite não
identificado como experimento. `--experiment-db` escolhe outro banco experimental.
`--source-db` identifica o caminho protegido; o detector não precisa ler o banco
de produção. Uma pasta de saída já concluída é recusada para preservar a execução.

Artefatos por execução:

- `pages.jsonl`: fontes, sinais, regiões e declarações, incluindo resíduos incertos.
- `sections.jsonl`: agrupamentos de spans por seção candidata.
- `issues.jsonl`: fontes físicas ausentes ou ambíguas.
- `summary.json`, `config.json`, `report.md`: totais, seleção e tabela de candidatos.
- `volumes.jsonl`: contagens de páginas, materiais e problemas por volume.
- `page_issues.jsonl`: erros de leitura e arquivos sem blocos XML reconhecidos.

Todos os candidatos permanecem `verified=false` e `import_ready=false`. O último
span observado não é anunciado como encerramento certificado de seção.

## Validação e limites

Rodada final: `data/index_entry_parser/editorial_regions_audit8_004/`. Rodadas
`_001` a `_003` preservam diagnósticos durante desenvolvimento e não devem ser
usadas como resultado final. A amostra original foi visualmente auditada antes
da implementação; usar suas aberturas como regressão não constitui teste cego
nem estimativa de precisão para o corpus inteiro.

Foram lidos 1.003 arquivos dos oito volumes, sem erros de leitura ou ambiguidade
de caminho; quatro arquivos não continham blocos XML reconhecíveis. O detector
produziu 41 agrupamentos candidatos de diferentes materiais, incluindo títulos
genéricos de grupo e fechamentos: isso não significa 41 índices independentes.

`audit_comparison.json` registra 13/13 aberturas de índices esperadas encontradas,
as páginas mistas PG009/845, PG100/777 e PG106/716, além da verificação de 1.003
hashes e 75.352 spans literais não sobrepostos. As duas pistas PL089/668 e
PG059/762 não abriram falsos índices. Não há medição de precisão/recall global
das regiões nem certificação dos 75.352 spans como conteúdo editorial correto.

O detector textual não pode recuperar a região que o OCR atual de PL143/806
omitiu. Seu intervalo observado termina na 805, enquanto a auditoria visual
estabeleceu continuação na 806. A comparação entre versões OCR/Tesseract e a
reconstrução em staging permanecem trabalho separado.

Outros limites: tipografia aproximada a partir de caixa textual, formatos não
reconhecidos, classificações XML incorretas, títulos sem marcadores, possíveis
continuações indevidas e textos bilíngues paralelos ainda separados. Não foi
implementada junção geral de versões linguísticas, extração completa de verbetes,
resolução de paginações ou aplicação ao banco. Os spans indicam ordem do OCR,
não coordenadas medidas na imagem.

Testes focados (sem API):

```bash
python -m pytest -q tests/test_editorial_regions_experiment.py \
  tests/test_index_coverage_experiment.py tests/test_sermon_summary_experiment.py
```

37 testes passaram, incluindo páginas mistas, título dividido, notas, ponteiros
de catálogo quebrados, palavras comuns como `capita`/`argumentum`, numeração por
seção, declarações sem escopo, lacunas, aliases de títulos bilíngues, spans com
entidades/CRLF, SQLite WAL e proteção do banco de origem.

A ampliação para execução integral passou em **39 testes**, acrescentando seleção
de todos os volumes/páginas e equivalência entre execução sequencial e paralela
por processos. As regras de identificação `editorial-regions-v1` foram mantidas.

## Execução integral autorizada

Executada em `data/index_entry_parser/editorial_regions_all_001/`, run
`14d958c306e4423fa09093dfa1d00cd6`, com 20 processos: **407 volumes/partes,
288.278 arquivos**, zero erros de leitura e zero fontes ambíguas no inventário.
PG: 164 diretórios/119.517 arquivos; PL: 223/152.665; PO: 20/16.096.

O resultado tem 3.249 agrupamentos candidatos, não índices certificados. A
conferência revelou **333 candidatos com mais de 100 arquivos observados** e
confirmou propagação indevida em exemplos PG080, PG012 e PL064. Uma menção em
prosa ou um item de catálogo pode iniciar uma região falsa, e a falta de uma
fronteira reconhecida pode prolongá-la no corpo da obra. Esses achados exigem
regras de continuidade/encerramento melhores antes de consumir as regiões como
limites seguros. Não houve correção automática nem importação dessa rodada.

Dos 1.066 arquivos sem blocos XML reconhecíveis, 987 declaram página vazia e
79 precisam de adaptação/revisão da marcação; alguns usam tags com colchetes.
Os totais persistidos conferem; hashes e spans de uma amostra estratificada de
60 arquivos também conferem. Ver `execution_report.md`, `execution_audit.json`,
`reviewed_anomalies.json` e `unrecognized_ocr_sources.jsonl` na pasta da execução.

## V2: continuidade com evidência e leitores alternativos

Motivação: a v1 herdava regiões sem evidência positiva por centenas de páginas.
Também confundia prosa iniciada por `index` com título e agrupava `FINIS TOMI`
com seções de erratas. Agora:

- `FINIS TOMI/VOLUMINIS/OPERIS` é evento terminal, não abertura persistente.
  ERRATA/CORRIGENDA/ADDENDA continuam sendo materiais candidatos.
- Palavras em prosa não viram títulos apenas pela posição inicial. Títulos de
  abertura como `DIALOGUS PRIMUS`, `PRAEFATIO` e `MONITUM` interrompem herança.
- Continuidade entre arquivos exige cabeçalho compatível ou estrutura de lista
  no prefixo anterior à próxima abertura. Conteúdo de uma nova seção não pode
  justificar a herança da anterior. Falta de apoio gera uma transição explícita
  `continuation_not_supported` e deixa o conteúdo incerto.
- Cabeçalho genérico INDEX com referências internas densas pode apoiar um índice
  herdado. Foi necessário para PG009/830, cujo OCR aglutinou verbetes em prosa
  longa. A primeira v2 cortava o índice em 829; o ajuste preservou 815–845.
- Não existe limite máximo de 100 páginas. Há teste de continuidade por 119
  páginas; as extensões reais continuam precisando de revisão.

`editorial_ocr_blocks.py` aceita os wrappers `<bloco>`, tags nominais como
`<texto_principal>` e tags entre colchetes com fechamento correspondente.
Conhece a variante `apparato_critico`. Não interpreta colchetes arbitrários,
reescreve OCR nem usa bbox. Spans continuam no arquivo original.

Auditoria das 79 fontes antes não reconhecidas: **48 passaram a fornecer 4.365
unidades textuais**; 22 declaram branco/ilegibilidade, quatro relatam imagem
ausente e cinco têm marcação sem conteúdo reconhecido (quatro `<pagina>` vazias
e uma declaração de imagem preta). São declarações do OCR, não confirmação
visual. Artefatos: `editorial_ocr_adapters_audit_001/{summary.json,sources.jsonl}`.

### Duas passagens e cache

O worker primeiro coleta linhas, sinais locais e notas de numeração de cada
arquivo; depois reconstrói as regiões em ordem física. O cache gzip é atômico
por volume/raiz e guarda fatos por caminho e SHA256. O fingerprint local inclui
as funções de detecção e o adaptador de blocos. A lógica de reconstrução tem
fingerprint separado. Alterar continuidade não força nova detecção local.

`--resume` lê os bytes atuais para conferir hashes: economiza parsing, **não
promete eliminar leitura física**. Mudança numa fonte invalida seus fatos; a
reconstrução posterior sempre é refeita, mesmo usando fatos vizinhos em cache.
Lacunas/erros interrompem o estado. Cache gzip ilegível é registrado e refeito.
O checkpoint de um volume concluído pode ser reutilizado após interrupção;
uma interrupção antes de gravar seu cache exige repetir esse volume. Use uma
pasta nova para os resultados; nunca apontar o cache a fontes OCR.

```bash
python scripts/identify_editorial_regions.py \
  --all-volumes --all-pages --workers 20 --executor process --verbose --resume \
  --out data/index_entry_parser/editorial_regions_next
```

### Resultados e comparação

Execução final `editorial_regions_all_v2_002`, run
`0a101a50e7e8498aafd37c66fb3b977d`: **407 volumes, 288.278 arquivos, zero erros**;
283.884 páginas reutilizaram sinais locais. A execução `_001` permanece como
diagnóstico anterior ao reparo da continuidade de PG009/830.

| Medida | v1 | v2 final |
|---|---:|---:|
| Regiões candidatas | 3.249 | 2.586 |
| Extensões superiores a 100 arquivos | 333 | 0 |
| Soma das extensões inclusivas | 130.118 | 9.061 |

**Redução não é medida de precisão.** Há sobreposições nessa soma, falsos
positivos e omissões ainda possíveis. O comparador registra 827 aberturas
removidas, 164 novas, 1.221 regiões com menos texto, 31 com mais texto e 1.170
inalteradas. Não infere fusões/divisões somente por sobreposição de páginas.
Preserva uma amostra estratificada por coleção/tipo/mudança, seed 73, sem verdict.

As 13 regiões de índices conhecidas da auditoria anterior preservaram exatamente
os spans observados. Isso é regressão de desenvolvimento, não avaliação cega.
Em PL143, o OCR ainda só sustenta o índice até 805; a região omitida em 806
continua dependendo de recuperação de outra fonte. Nova amostra de 60 arquivos
(20 por coleção) teve hashes, quotes e spans conferidos, sem avaliação editorial.

```bash
python scripts/compare_editorial_region_runs.py \
  --before data/index_entry_parser/editorial_regions_all_001 \
  --after data/index_entry_parser/editorial_regions_all_v2_002 \
  --out data/index_entry_parser/region_comparison_next
```

### Reaproveitamento das extrações anteriores

`audit_parser_region_alignment.py` abre os dois SQLite com `mode=ro` e
`query_only=ON`. Revalida hash do arquivo atual contra ambas as execuções e os
spans literais de cada unidade antes de cruzá-la com as regiões. Não move lemas,
reclassifica referências nem remove candidatos originais.

```bash
python scripts/audit_parser_region_alignment.py \
  --parser-run 1dfc8043e93e40a1b773d32824d8364e \
  --region-run 0a101a50e7e8498aafd37c66fb3b977d \
  --out data/index_entry_parser/parser_region_audit_next
```

Execução `discovered_parser_region_audit_002`: 2.205 páginas, 214.498 unidades:

- 182.346 inteiramente dentro de regiões candidatas de índice.
- 2.604 dentro de outros materiais editoriais.
- 29.547 sem região candidata atribuída.
- Uma atravessa duas regiões: PL157/655, com cabeçalho e título concatenados ao
  verbete `Recordari`. Permanece para revisão; não foi dividido automaticamente.

Não são 182.346 verbetes validados: apenas compatibilidade geométrica de origem.
Entre os não atribuídos, **28.472 unidades em 256 páginas** têm cabeçalhos de
índice, mas não abertura/continuidade sustentada pelo detector. Estão em
`orphan_index_pages.jsonl`, sem inventar seção. Exemplos dirigidos no OCR:
PG122/777 (`INDEX IN CEDRENUM`), PL079/731 (comentários de Gregório), PL205/508
(nota `Revocetur`, variante ainda não reconhecida), PL218/659 (referências entre
tomos da coleção) e PO006/712 (`TABLE DES NOMS PROPRES`, subscritos).
Não descartar esses itens como falsos positivos: são a próxima fila mecânica
para recuperar aberturas, contexto e continuidade.

Cada auditoria gera `assignments.jsonl`, `summary.json`, `issues.json`,
`review_sample.json` e `orphan_index_pages.jsonl`. Não alimenta automaticamente
Qwen/Jev nem altera banco principal, OCR ou versões anteriores. A recuperação
da região perdida de PL143, ampliação de folhas de rosto e avaliação independente
de fac-símiles permanecem pendentes.

Validação desta rodada: **57 testes passaram**, incluindo fronteiras internas,
continuidade longa e OCR aglutinado, spans de formatos alternativos, cache,
invalidação por fonte/código, reconstrução de dependências, comparação e proteção
do banco original. Nenhuma API foi utilizada.

### Recuperação posterior das páginas órfãs

A fila de 256 páginas / 28.472 unidades tem agora uma etapa separada de
[recuperação mecânica de regiões](../recuperacao/orphan_index_recovery_experiment.md).
Ela expande vizinhos de forma limitada, preserva aberturas desconhecidas e grava
propostas em `orphan_recovery.sqlite`, sem modificar este inventário anterior.
Os resultados finais desta rodada estão em
`data/index_entry_parser/orphan_recovery_all_004/`.
