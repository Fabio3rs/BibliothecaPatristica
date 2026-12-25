# Recuperação de aberturas em cabeçalhos — 2026-11-07

Campanha: `data/index_catalog/header_openings_20261107_002/`.
Baseline anterior à mudança: `data/index_catalog/header_openings_20261107_001/before/`.

## Resultado incorporado ao catálogo experimental

| Seção | Páginas físicas | Registros com referências |
| --- | --- | ---: |
| PG151 — assuntos das homilias de Gregório Palamas | 687–690 | 277 |
| PO009 — TABLE DES CITATIONS, incluindo trecho final de outras citações | 678–679 | 109 |
| PO009 — nomes próprios siríacos e palavras estrangeiras/notáveis | 680–685 | 563 |
| Total | 12 páginas | 949 |

Antes, nenhuma dessas três regiões era selecionada pelo detector. Depois da
correção, as três foram extraídas sem propostas com spans inválidos. Os sumários
seguintes (PO009/686 e PG151/691) ficam em regiões distintas.

Os 949 registros foram adicionados, com proveniência e FTS, ao catálogo
`data/index_catalog/consolidated_search_20261106_001/search.sqlite`. Nenhum registro
anterior foi substituído. Fontes OCR e bancos canônicos não foram alterados.

| Catálogo | Antes | Depois |
| --- | ---: | ---: |
| Registros | 379.802 | 380.751 |
| Volumes representados | 264 | 266 |
| Registros com destinos candidatos navegáveis | 344.736 | 344.736 |
| Registros sem destino candidato | 35.066 | 36.015 |

Esta rodada aumentou a extração pesquisável, não a localização de destinos. Os
949 registros novos permanecem na fila de localização. A cobertura de candidatos
físicos passa de 90,77% para 90,54% porque o denominador cresceu.

## Regras implementadas

Em `editorial_regions_experiment.py`, um título descritivo sem paginação, situado
em blocos `cabecalho`, pode abrir uma região quando acompanhado de pelo menos
duas linhas com localizadores e densidade mínima de lista. Blocos consecutivos
de cabeçalho fornecem os subtítulos; texto principal nunca é incorporado ao título.
`INDEX` ou `ΠΙΝΑΞ` isolados continuam insuficientes. Cabeçalhos numerados continuam
sendo repetição, inclusive os iniciados por paginação entre colchetes.

`ΠΙΝΑΞ ... ΚΑΤΑ ΑΛΦΑΒΗΤΟΝ` identifica o formato alfabético grego. A declaração
de PG151/687, `Hujusce voluminis col. 9 ; sed require ad numeros crassiores textui
insertos`, preserva o namespace de numeração interna destacada. Os 277 grupos
não são convertidos em colunas PG.

`TABLE ANALYTIQUE DES MATIÈRES` abre uma região de sumário, encerrando a herança
do índice anterior. PG060/15 permanece catálogo de obras; PO017/549–550 não abre
indevidamente um índice temático a partir do título genérico `INDEX`.

Em `unrepresented_region_recovery.py`, subtítulos em blocos de cabeçalho adjacentes
à abertura passam a integrar o contexto literal com spans e fonte.

Em `missing_po_region_parser.py`:

- Cabeçalhos bíblicos abreviados, como `Rom.`, `I Cor.` e `HÉBR.`, substituem o
  contexto anterior, com proveniência. `AUTRES CITATIONS` limpa livro/capítulo.
- Subscritos Unicode e underscores preservam a separação entre página e
  subdivisão. `34₁₂ 35₁` oferece páginas candidatas 34 e 35, sem transformar 12
  em outra página. A interpretação da subdivisão como linha permanece sinalizada
  como não verificada quando não há declaração editorial explícita.
- 409 registros recebem essa representação tipográfica; 263 registros de PO009
  permanecem com namespace de página simples. O texto original não é normalizado
  destrutivamente nem reescrito.

## Verificação e limites

126 testes focados passaram, incluindo abertura, continuidade, controles negativos,
spans literais, abreviações bíblicas e subscritos. Um replay da extração produziu
os mesmos 949 registros, campo a campo, em ordem de ID.

`validation.json` registra a comparação, conservação dos spans e controles.
`sample.json` contém 15 registros sorteados com seed 20261107, cinco por seção,
inspecionados contra o texto OCR. Não houve nova auditoria visual nesta rodada;
isso não mede recall do impresso nem certifica que todo OCR foi corretamente
segmentado.

Resíduos continuam exportados em `extraction/residuals.jsonl`, incluindo 101
trechos sem gramática de referência, quatro caudas incompletas e três referências
com pontilhado não reconhecidas. Cabeçalhos e notas também são contabilizados
como resíduos editoriais legítimos. Há oito registros com expressão de citação
ainda não interpretada e continuações que requerem contexto. Não somar todas
essas contagens como verbetes omitidos: são categorias diferentes.

O próximo trabalho é localizar os destinos usando os namespaces corretos e
recuperar continuações a partir desses resíduos. PO009 exige distinguir a
paginação de fascículo; PG151 exige a numeração interna destacada.

## Reprodução a partir do OCR atual

O manifesto versionável `docs/fixtures/index_rebuild/header_index_openings_selection.json`
preserva a seleção de volumes e janelas; não contém cópia de entradas. Os spans
são regenerados antes da extração. Use diretórios novos:

```bash
python scripts/identify_editorial_regions.py \
  --page PO009:678 --page PG151:687 --context-pages 10 --tail-pages 0 \
  --workers 2 --executor process \
  --cache-dir data/index_catalog/header_replay/cache \
  --experiment-db data/index_catalog/header_replay/regions.sqlite \
  --out data/index_catalog/header_replay/regions

python scripts/recover_unrepresented_index_regions.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --regions data/index_catalog/header_replay/regions/sections.jsonl \
  --selection-manifest docs/fixtures/index_rebuild/header_index_openings_selection.json \
  --workers 2 --out data/index_catalog/header_replay/extraction
```

Com o manifesto explícito, a seleção não depende da ausência dos volumes no
catálogo; pode ser repetida depois da incorporação. Nesse modo o catálogo é
somente proveniência e não é consultado para obter as entradas. O CLI ainda
exige seu argumento para compatibilidade com a incorporação posterior.

Incorporação realizada nesta rodada:

```bash
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/header_openings_20261107_002/extraction/search.sqlite
```

Não reaplicar cegamente um replay após alterações de OCR sobre ocorrências já
presentes: comparar e reconciliar ocorrências primeiro, pois seus spans/IDs podem
mudar. Esta campanha acrescentou dois volumes antes inteiramente ausentes.

Atualização: os destinos foram tratados posteriormente em
[Destinos de PG151 e PO009](header_opening_target_links.md): 935 dos 949 registros
ganharam candidatos de arquivo. Os números desta página preservam o resultado
da etapa de extração, anterior à localização.
