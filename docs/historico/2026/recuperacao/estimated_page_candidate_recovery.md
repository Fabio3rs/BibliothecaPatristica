# Recuperação determinística de arquivos por paginação e contexto de obras

Implementação: `scripts/recover_estimated_page_candidates.py` e
`tools/indexing/estimator_candidate_recovery.py`.

O objetivo é fornecer arquivos OCR candidatos para registros `source_only` do
catálogo experimental. Não exige localizar um parágrafo para disponibilizar uma
página candidata. Não altera o catálogo ativo, os OCRs nem qualquer banco de origem.

## Fontes e leitura

- Catálogo indicado por `data/index_catalog/current_search.json`, ou `--catalog`.
- `data/editorial_page_estimator.db`: observações de cabeçalhos e rodapés. O
  estimador existente é reutilizado com `readonly_cache=True`. Observações de
  arquivos alterados são recalculadas em memória; o cache não é atualizado.
- `data/patristic_indices.db`: `works`, `index_sections`, `index_entries`, incluindo
  `raw_json`, relações de obra, notas de numeração e referências de origem.
- OCR atual em `teste/<volume>/text`, escolhendo arquivos com a rotina existente
  `discover_preferred_pages`.

Todas as conexões de entrada usam URI `mode=ro` e `PRAGMA query_only=ON`. O SQLite
experimental de saída usa WAL, com um único gravador no processo principal.

Consulta em 2026-11-07: o banco de obras tinha 4.730 obras em 401 volumes,
1.902 seções em 407 volumes/partes, 927 seções com `work_key`, 157.063 entradas e
74.799 entradas com `target_file` preenchido. São registros existentes, não uma
certificação independente dos destinos.

## Algoritmo e limites

1. Selecionar pendências do catálogo por volume, em ordem de ID.
2. Separar referências com namespace interno, livros/capítulos/tomos romanos,
   herança `ibid.` e formatos ainda não interpretados. Não converter esses números
   em paginação automaticamente. Para `page_line`, usar somente `page_raw` dos
   tokens já extraídos. Intervalos arábicos simples são expandidos até 200 passos;
   intervalos invertidos ou abreviados ficam explícitos para outra gramática.
3. Separar os arquivos em sequências físicas contíguas antes de chamar o estimador.
   Lacunas e sufixos duplicados interrompem propagação. O sufixo é usado para
   adjacência física, nunca como número editorial.
4. Inverter as hipóteses do estimador para número editorial → vários arquivos.
   Preservar as cinco hipóteses fornecidas pelo estimador, suas evidências e
   conflitos. Um número isolado do corpo não é considerado paginação; consenso
   de sequência e ajustes pelos vizinhos permanecem candidatos, não certificados.
5. Acrescentar âncoras do índice de obras somente quando `reference_kind` declara
   `editorial_column`/`editorial_page`, `page_ref_raw` contém um único localizador
   e `target_file` existe entre os arquivos atuais. A âncora mantém ID e seção do
   registro original e recebe prioridade inferior às hipóteses do estimador.
6. Associar a página-fonte às seções conhecidas e, quando houver `work_key`, usar
   intervalos físicos da obra como preferência de ranking. Não eliminar os demais
   destinos. Páginas mistas podem ter várias seções. Obras que contêm o arquivo
   candidato são anotadas separadamente como contexto do destino, sem afirmar
   que a referência é exclusiva daquela obra.
7. Registrar se o span da referência ainda coincide com o OCR atual. Divergências
   são avisos que acompanham o candidato, não um bloqueio por hash.

Um número de namespace desconhecido é uma **hipótese de paginação**. Não há ainda
verificação lexical ou semântica nesta camada. Recomeços de paginação, edições
paralelas e obras com limites incorretos podem produzir alternativas erradas.
As notas livres do banco são preservadas; o script não interpreta automaticamente
seu conteúdo como regras. PO é encaminhada a um mapa de coleção específico,
pois este estimador suporta PG e PL.

## O que o índice de obras acrescenta

Exemplos de proveniência consultados:

- `PL058:section:volume_front:elenchus:001`, `raw_json.numbering_note`: o `col. 11`
  explícito e os números desse inventário são referências editoriais de Migne,
  não sufixos dos arquivos. A entrada `index_entries.id=1331821` preserva
  `reference_kind=editorial_column`, literal e destino; este é mantido como
  âncora candidata não revisada.
- `PL098:section:volume_front:elenchus:002`, `raw_json.numbering_note`: `800–814`
  no cabeçalho é cronologia; `col. 9` estabelece uma convenção do ELENCHUS.
  Essa convenção não autoriza converter os números de outros índices internos
  do mesmo volume em páginas.
- `PL015:volume_end:index_rerum:001` delimita o índice nas páginas físicas
  521–559, mas não possui `work_key`. Dá contexto da seção, sem inventar vínculo
  exclusivo com uma obra.

Não se executa `reconcile_work_index_anchors.py --apply`, nem importação canônica.

## Executar

Piloto:

```bash
python scripts/recover_estimated_page_candidates.py \
  --volume PL015 --volume PL058 --volume PL098 --workers 2 \
  --out data/index_catalog/estimated_pages_pilot
```

Todos os volumes representados no catálogo com registros sem candidato:

```bash
python scripts/recover_estimated_page_candidates.py \
  --all-volumes --workers 20 \
  --out data/index_catalog/estimated_pages_all
```

`--limit-per-volume N` limita registros por ID, não constitui amostra aleatória.
`--window 4` controla a janela local do estimador; seu consenso de sequência
mantém os parâmetros existentes. Use saída vazia para preservar resultados
anteriores. Não há chamadas de inferência.

## Artefatos e reprodução

- `candidates.sqlite`: tabelas `results`, `candidates`, `volume_context`, `runs`.
- `results.jsonl`: referência, proveniência, rota, contextos e todos os candidatos.
- `results.csv`: visão por item e primeiro arquivo candidato.
- `summary.json`, `report.md`: contagens e parâmetros.

`volume_context` preserva obras, seções, entradas do índice de obras, observações
estimadas e inventário de arquivos (tamanho/mtime). O hash lógico mede a saída
ordenada e independe do número de workers. Mudanças nas entradas devem mudar os
resultados; hashes são para rastreabilidade, não para exigir certificação.
O cache original pode ser dispensado: sem ele as observações são refeitas em
memória, sem criar um cache na origem. O processamento é determinístico para as
mesmas fontes, seleção de arquivos, parâmetros e implementação.

## Piloto de 2026-11-07

| Volume | Pendências examinadas | Com candidato | Contexto de obra no destino |
|---|---:|---:|---:|
| PL015 | 2.455 | 339 | 22 |
| PL058 | 2.147 | 2.092 | 2.092 |
| PL098 | 1.852 | 0 | 0 |

São 2.431 registros com hipóteses físicas, ainda fora do catálogo ativo. Em PL015
os primeiros candidatos incluem 135 consensos de sequência, 2 cabeçalhos diretos
e 202 casos com evidência mais fraca. Em PL058: 1.748 consensos e 344 cabeçalhos.
A mediana é um arquivo; máximos de 3 em PL015 e 4 em PL058.

As 1.852 referências de PL098 são `internal_text_number` e permanecem nessa rota.
O banco consultado não trouxe uma ligação direta entre essas páginas-fonte e
seções com obra associada. Este piloto não demonstrou recuperação de capítulos
internos; demonstrou recuperação de paginação e enriquecimento do contexto.

Foram reutilizadas 1.183 observações do cache, sem inferência. Um span de PL015
ficou não confirmado; o aviso permanece junto à hipótese. Ainda não há estimativa
de Precision@K/Recall@K: as contagens medem cobertura de candidatos. A próxima
validação pode amostrar essas listas, distinguindo consenso e evidência fraca.

Testes: `pytest tests/test_editorial_page_estimator.py tests/test_estimator_candidate_recovery.py`.
Incluem cache obsoleto somente leitura, falta de cache, lacunas físicas, capítulos
versus páginas, linhas, alternativas, âncoras tipadas e reprodução com 1/2 workers.

## Campanha global de 2026-11-07

Execução com `--all-volumes --workers 20`, sem limite de itens:
`data/index_catalog/estimated_pages_all_20261107_001`.

Foram examinados os **79.664 registros `source_only`**, em **250 volumes/partes**
do catálogo ativo. Isso cobre todas as pendências cadastradas nesse estado;
não equivale a uma nova extração dos 407 volumes nem inclui material ainda não
representado no catálogo. A conferência por ID encontrou zero omissões e zero
IDs inesperados. Todos os arquivos candidatos existem; `PRAGMA quick_check=ok`.

| Coleção | Pendências examinadas | Com algum candidato | Sem candidato nesta camada |
|---|---:|---:|---:|
| PG | 27.871 | 14.333 | 13.538 |
| PL | 50.378 | 27.873 | 22.505 |
| PO | 1.415 | 0 | 1.415 |
| Total | 79.664 | 42.206 | 37.458 |

Dos 42.206 registros com candidatos, **42.177 têm pelo menos um arquivo diferente
do arquivo-fonte do índice (52,94% da fila)**. Os 29 restantes só apontam ao
próprio arquivo-fonte e não demonstram recuperação de destino distinto. As
listas preservam 76.906 relações, para 18.074 arquivos, em 210 volumes/partes.

Tamanho das listas: 21.994 registros têm um candidato, 19.481 têm 2–5, 714 têm
6–20 e 17 têm mais de 20 (máximo 70). Não há truncamento silencioso ao top 20.
Os primeiros candidatos têm 36.324 consensos de sequência, 4.208 evidências de
cabeçalho direto e 1.674 evidências mais fracas. Isso não mede acerto sem revisão.

Principais motivos dos 37.458 registros sem candidato:

| Rota restante | Registros |
|---|---:|
| Namespace interno/especializado | 10.839 |
| Contexto romano a interpretar | 9.593 |
| Número sem candidato no mapa | 7.400 |
| Herança editorial, como ibid. | 7.259 |
| Formato ainda não interpretado | 2.122 |
| Mapa específico da coleção | 213 |
| Intervalos, ausência de número ou tokens página/linha | 32 |

Esses motivos são rotas do recuperador; não constituem diagnósticos de erro no
impresso ou no OCR. As 1.415 pendências de PO se distribuem por várias rotas; 213
chegam especificamente ao encaminhamento para mapa de coleção.

O banco de obras fornece contexto de destino para 27.481 registros, e contexto
da obra da seção-fonte para 5.095. Foram reutilizadas 142.490 observações e
recalculadas 7.925 em memória. Há 6.148 spans-fonte não confirmados, preservados
com aviso. Uma entrada histórica tinha `raw_json` como string JSON: o leitor
agora preserva o dado original e marca metadados não interpretados, sem interromper
o processamento nem alterar a fonte.

Para regenerar o relatório agregado sem recalcular os mapas:

```bash
python scripts/summarize_estimated_page_candidates.py \
  --run data/index_catalog/estimated_pages_all_20261107_001
```

Saídas adicionais: `overview.json` e `overview.md`, com motivos, exemplos,
ranking dos volumes e verificação de cobertura. A correção do leitor e o relatório
foram verificados por 33 testes focados. Não houve integração automática ao
catálogo ativo nem escrita nos três bancos de origem.
