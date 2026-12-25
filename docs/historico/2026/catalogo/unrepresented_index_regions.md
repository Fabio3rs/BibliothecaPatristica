# Regiões de índices anteriormente sem registros pesquisáveis

Campanha mecânica de 2026-11-06. Os OCRs e bancos canônicos permaneceram somente
leitura. O catálogo experimental ativo foi atualizado incrementalmente:
`data/index_catalog/consolidated_search_20261106_001/search.sqlite`.

## Escopo e resultado

O inventário `editorial_regions_all_v2_002/sections.jsonl` indicava 102 regiões
em 39 volumes ausentes do catálogo. Foram lidos os 381 arquivos únicos dessas
regiões, com 20 workers. Há 396 relações página–região devido a sobreposições.
Todas foram processadas; nenhum arquivo indisponível e nenhuma proposta com
span literal inválido permaneceu na execução final. Isso verifica coordenadas
e literalidade, não a completude ou a correção editorial de cada verbete.

| Medida | Antes desta campanha | Depois |
| --- | ---: | ---: |
| Volumes representados no catálogo | 227 | 257 |
| Registros pesquisáveis | 337.930 | 376.850 |
| Registros com candidato físico | 275.013 | 293.288 |
| Registros sem candidato físico | 62.917 | 83.562 |
| Ligações registro–arquivo | 744.101 | 791.933 |

Foram incorporados 38.920 registros com referência impressa: 18.275 receberam
candidatos físicos aproximados e 20.645 continuam pesquisáveis pela origem.
Os registros incluem cláusulas, subentradas, índices bíblicos, capitula e sumários;
não correspondem necessariamente a 38.920 verbetes históricos independentes.

Todos os destinos novos desta rodada vieram da peneira de cabeçalhos numéricos,
sem um mapa editorial específico confirmado. Continuam com os avisos
`approximate_header_candidate` e `same_volume_search_scope_not_editorial_binding`.
Não são destinos certificados, nem medição de Precision/Recall@K.

O denominador cresceu: a cobertura passou de 81,38% para 77,83%, apesar dos
18.275 registros adicionais com candidatos. Não houve perda de destinos prévios.

Validação final: 71 testes focados passaram; busca FTS exercitada com registros
novos de PL062; `quick_check=ok`; 376.850 linhas na FTS; nenhum ID ou par
registro–arquivo dos insumos perdido e nenhum destino navegável com arquivo ausente.

Fontes da execução:

- `data/index_catalog/unrepresented_regions_20261106_002/summary.json`: extração congelada.
- `execution.jsonl`: estado de cada página–região; `regions.jsonl`: aberturas/notações.
- `residuals.jsonl`: material não interpretado, com fonte e spans.
- `localization_summary.json`, `by_volume.csv`, `report.md`: visão atual dos registros no catálogo.
- `zero_record_findings.json`: diagnóstico literal das nove partes sem registros.
- `data/index_catalog/unrepresented_po003_refresh_20261106_002/`: revisão local de PO003.

## Gramáticas e evidências editoriais

Os parsers são puros e não recebem instruções diferentes por ID de volume. A
seleção usa regiões candidatas; as gramáticas usam assinaturas e avisos textuais.

| Origem física | Evidência / convenção | Tratamento |
| --- | --- | --- |
| PG043/196 | “Romani Præfationem, Arabici notas designant” | Prefácio/notas, sem converter números em páginas |
| PG043/474 | “numeros grandiores textui insertos” | Numeração interna |
| PG043/613 | “a col. 941 typis grandioribus in textu sunt expressi” | Numeração interna; 941 não vira referência de cada verbete |
| PL098/223 e /441 | “numeris crassiioribus/crassioribus in textu insertis” | Numeração interna; tolerância mecânica à grafia OCR |
| PG161/61, PL105/96, PL167/921 | Avisos de números destacados inseridos no texto | Numeração interna, mapa ainda necessário |
| PG058/417 e continuação | `a. m.`, `p. m.`, `c. m.` e variantes | Preservação dos qualificadores literais |
| PL088/664 e continuação | Duas colunas de números e travessões | Namespace paralelo; coluna/destino ainda não atribuído |
| PL140, PL160/295, PL172/123 | Capítulos prefixados ou referências `cap.` | Capítulos/livros separados de paginação |
| PO003/127–128 | Aviso “page et à la ligne” | Página separada de linha; números de linha não geram destinos |
| PO003/129–130 | `TABLE DES CITATIONS DE L'ÉCRITURE`, `TABLE DES MATIÈRES` | Títulos locais interrompem a notação anterior; listas de páginas |
| PO012/818 | Aviso de números entre parênteses correspondentes a capítulos | Namespace de capítulo |
| PO019/626, /629, /631 | Avisos alternam logia, páginas e logia | Contexto sequencial, sem aplicar uma regra única à região inteira |

As fontes completas, quotes e offsets estão em `regions.jsonl` e, para as
transições locais da revisão PO003, em `metadata_json.namespace_evidence`.
PG043/620 tem título latino da mesma obra de /613, mas não repete a convenção;
permanece `unknown`, sem herança automática entre seções.

### Continuidade e correção de PO003

O inventário por vezes registra uma scope por linha. O helper
`coalesce_region_scopes` une apenas intervalos separados por whitespace no mesmo
bloco XML, seção e tipo. Guarda `component_spans`; não atravessa texto desconhecido
ou blocos. Isso recupera entradas multilinha sem inventar continuidade.

Em PO003, 92 registros das páginas 129–130 estavam classificados com a notação
página/linha da página anterior. O título explícito, mesmo fora da scope regional,
passou a encerrar essa herança. O helper de referências também reconhece vírgulas
e notas explícitas (`27,13`, `32 n. 1`). `171 V. ...` e `29,` permanecem pendentes.

A revisão atualizou metadados de 162 ocorrências sem candidato, mantendo id,
proprietário, referência e spans. As 69 já ligadas foram preservadas. As versões
anteriores dos metadados e da localização estão em `item_revision_history`.
151 ocorrências revisadas ganharam candidatos. Não houve criação ou perda de
registros nessa revisão.

## Reprodução

Primeira seleção: ausência de registros no catálogo + tipos de região elegíveis.
Para repetir a mesma população depois da incorporação, use o manifesto congelado:

```bash
python scripts/recover_unrepresented_index_regions.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --regions data/index_entry_parser/editorial_regions_all_v2_002/sections.jsonl \
  --selection-manifest data/index_catalog/unrepresented_regions_20261106_002/summary.json \
  --workers 20 --out data/index_catalog/unrepresented_regions_replay_001
```

Sem `--selection-manifest`, seleciona somente volumes ainda ausentes. `--volume`
restringe a seleção. `--out` exige diretório novo. Para OCR alterado, atualize também
as regiões cujos offsets mudaram; o replay não realinha automaticamente offsets
antigos. Divergência do hash global, sozinha, não impede extração literal atual.

```bash
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement CAMINHO_DO_SUPLEMENTO/search.sqlite

python scripts/consolidate_index_search.py localize \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 --workers 20
```

`add-supplement` preserva registros existentes e é idempotente para a mesma origem.
O modo explícito `--refresh-unlinked` permite revisar somente metadados/rótulo de
ocorrências regionais literais idênticas sem candidatos. Preserva histórico,
reabre sua localização e não modifica ocorrências que já possuem candidatos.
Mudança de proprietário, referência, fonte, hash ou spans exige outro fluxo de
reconciliação; não é uma substituição silenciosa.

```bash
python scripts/report_unrepresented_index_regions.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --campaign data/index_catalog/unrepresented_regions_20261106_002 \
  --survey data/index_entry_parser/global_targets_20261106_004/by_volume.csv \
  --regions data/index_entry_parser/editorial_regions_all_v2_002/sections.jsonl

python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
python scripts/consolidate_index_search.py verify \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

## Fila da rodada regional original

Dos 407 volumes/partes, 150 ainda não têm registros no catálogo: nove com sinais
de índice, 128 com outros materiais editoriais e 13 sem sinais no inventário.
Isso não demonstra ausência de índices impressos.

Os nove foram lidos no OCR, sem nova conferência fac-similar nesta rodada:

| Volume | Formato ainda não atendido |
| --- | --- |
| PG031 | Enumeração arábica/grega dos Moralia |
| PG065 | Seções da vida de Porfírio e continuação entre colunas |
| PG095 | Índice temático com ordinais gregos em blocos marginais separados |
| PG130 | Títulos bilíngues da Panoplia |
| PG150 | Foliação de manuscrito e sumário de sete livros |
| PG160 | Capitula gregos reiniciados por livro |
| PL096 | Referência prefixada `(Lib. II, interrog. 45.)` antes das proposições |
| PL129 | Catálogo de fórmulas, remissão a PL087 e tabela numérica grega |
| PL148 | `INDEX. CAPITULORUM` e catálogos de obras prefixados |

Na ordem de cobertura, o próximo trabalho é atender esses prefixos/ordinais,
começando por PL096 e PG095, antes dos 128 volumes de outros materiais. Na
localização, os 11.061 novos registros com numeração interna explícita constituem
uma fila delimitada para mapas de números no corpo; não precisam de embeddings
para reconhecer a convenção. As ambiguidades continuam disponíveis na busca.

### Atualização: PL096 e PG095 incorporados

A campanha `internal_sections_20261106_004` acrescentou 775 registros, dos quais
439 têm candidatos físicos, em duas famílias com mapas internos especializados.
O catálogo contém agora 377.625 registros, 293.727 com candidatos, em 259 volumes.
Restam 148 volumes sem registros, sete deles com sinais de índice. Os números e
limites da rodada regional original acima são históricos; consulte
[a documentação da nova campanha](../../../indices/recuperacao/internal_index_sections.md) para reprodução,
conferências fac-similares, limitações e pendências.

Atualização seguinte: [PG031 e PG065](../../../indices/recuperacao/ordinal_index_sections.md) acrescentaram
263 registros com candidatos físicos. Total ativo: 377.888 registros, 293.990 com
candidatos, em 261 volumes. Restam cinco volumes com sinais de índice sem registros
(PG130, PG150, PG160, PL129 e PL148); o inventário de ausências foi atualizado.

### Atualização 2026-11-06: PG130 / PG150

A campanha de [títulos, livros e catálogo manuscrito](../../../indices/recuperacao/named_division_sections.md)
incorporou 132 registros e 75 ligações a arquivos ao catálogo experimental. São
263 volumes representados; restam PG160, PL129 e PL148 entre os volumes sem
registros que possuem pistas explícitas de índice. Referências a fólios externos
permanecem estruturadas, com proveniência, sem conversão para páginas do volume.
