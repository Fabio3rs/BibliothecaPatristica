# Recuperação das prioridades — 2026-11-07

Rodada determinística sobre PL003, PL098 e PG058, seguida da extração de uma
seção completa de PL218. OCR e bases canônicas permanecem intactos. Somente
o catálogo experimental recebe registros e ligações candidatas adicionais.

## Destinos dos registros existentes

| Volume | Pendentes examinados | Ganharam arquivo | Continuam sem arquivo | Links novos |
| --- | ---: | ---: | ---: | ---: |
| PG058 | 2.113 | 2.108 | 5 | 5.852 |
| PL098 | 1.851 | 1.768 | 83 | 2.932 |
| PL003 | 1.746 | 1.489 | 257 | 1.778 |
| Total | 5.710 | 5.365 | 345 | 10.562 |

5.253 registros têm candidatos para todos os localizadores contabilizados;
112 têm cobertura parcial. Isso mede disponibilidade de candidatos, não
precisão, recall do impresso ou certificação dos lemas. As alternativas são
mantidas; um índice pode apontar a várias páginas.

- [PG058](../pg/pg058_priority_targets.md): paginação entre colchetes através de
  PG057 e PG058. Marcadores e continuações delimitadas, tradução paralela
  com score menor; as cinco pendências excedem a sequência comprovada.
- [PL098](../pl/pl098_priority_targets.md): duas numerações internas independentes
  de Cenni. Evita os números dos preliminares e os cabeçalhos PL. Restam
  referências além das âncoras, números baixos e `ibid.` sem antecedente.
- [PL003](../pl/pl003_tertullian_targets.md): índice de Tertuliano publicado no
  volume seguinte, remetendo a PL001/PL002. Preserva problemas de segmentação
  legada e relações contextuais ainda não decodificadas.

## Extração de PL218

O [índice III de autores](../pl/pl_corpus_index_grammar.md), físicos 101–121,
produziu **2.417 registros** em 21 arquivos antes ausentes do catálogo.
A nota distingue data biográfica, tomo e coluna. 2.288 registros têm pelo
menos um dos 3.176 átomos explicitamente utilizáveis por tomo/coluna.
Também foram preservadas remissões textuais e referências apenas a tomos.

Há duplicações no OCR de PL218/102: 30 ocorrências repetidas literalmente
ficaram sinalizadas, e variantes de duplicações podem permanecer. Portanto
2.417 não é contagem de autores únicos certificados. Nove linhas finais
foram recuperadas de um bloco classificado como cabeçalho pelo OCR.

A auditoria de conservação contabilizou 138.240 caracteres de corpo:
123.864 consumidos por candidatos, 14.376 residuais, zero sobreposição de
spans e 58 ocorrências numéricas residuais. Resíduos incluem material legítimo
e texto ainda não interpretado; consumo não equivale a qualidade semântica.

A localização subsequente já ofereceu arquivos a **1.624 desses registros**,
em **2.578 ligações**; 793 continuam sem arquivo. Há 1.345 registros com todos
os localizadores contabilizados encontrados e 279 parciais. A camada consulta
`editorial_page_estimator.db` somente para leitura, restringe o mapa às chaves
solicitadas e relê os cabeçalhos dos destinos candidatos. Não varre novamente
todo o OCR nem escreve no cache. A receita de regeneração do cache está na
documentação da gramática.

Uma negativa real corrigiu a primeira versão antes da integração: o OCR de
PL178/462 escreve `9:9 … 910`. Isso não pode virar coluna 9 para Abælardus.
Fragmentos numéricos com pontuação interna foram excluídos; score de par forte
exige par consecutivo no cabeçalho atual. As rodadas preliminares de localização
de PL218 (`001` e `002`) não foram incorporadas. A versão final é `003`.

## Reprodução

Selecionar referências pendentes atuais, mantendo os registros originais:

```bash
python scripts/locate_priority_index_sections.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --workers 20 --out data/index_catalog/priority_targets_NEW
```

`--volume PL003` (repetível) limita o trabalho; `--include-linked` também
audita os já vinculados. O executor grava `selected.sqlite` com ocorrências
inalteradas e `targets/` com mapas, relações SQLite/WAL, JSONL, CSV e
`pending.csv`. O snapshot é derivado do catálogo, não uma nova fonte canônica.

Repetir o mesmo conjunto, inclusive sem abrir o catálogo:

```bash
python scripts/locate_reviewed_index_sections.py \
  --extraction data/index_catalog/priority_targets_NEW/selected.sqlite \
  --workers 1 --out data/index_catalog/priority_replay_NEW
```

Os mapas são reconstruídos do OCR atual. As rotas também funcionam sobre uma
extração regenerada com os campos de proveniência esperados. Esta entrega não
declara que todas as camadas históricas do catálogo já sejam regeneráveis.

Reconstruir a seção completa de PL218 antes de selecionar páginas novas:

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pl_corpus_index_sections.json \
  --workers 20 --out data/index_catalog/pl218_authors_NEW
python scripts/select_missing_index_pages.py \
  --extraction data/index_catalog/pl218_authors_NEW/extraction/search.sqlite \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/pl218_authors_NEW/supplement
```

Integração experimental, separada dos cálculos:

```bash
python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/priority_targets_NEW/targets/relations.sqlite
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/pl218_authors_NEW/supplement/search.sqlite
python scripts/locate_reviewed_index_sections.py \
  --extraction data/index_catalog/pl218_authors_NEW/supplement/search.sqlite \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --workers 20 --out data/index_catalog/pl218_author_targets_NEW
python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/pl218_author_targets_NEW/relations.sqlite
```

Após uma incorporação, o seletor de páginas novas naturalmente retorna menos
itens. A extração integral continua independente do catálogo e preserva a mesma
população. Não somar a extração integral e o suplemento como ganhos separados.

## Verificação e artefatos

Mapas/overlay final: `data/index_catalog/priority_targets_20261107_002/`;
seleção original: `priority_targets_20261107_001/selected.sqlite`.
Extração: `data/index_catalog/pl218_authors_20261107_001/`.

Foram conferidos **8.268 spans literais em 1.515 arquivos**, sem divergências.
Execuções com um e 20 workers produziram o mesmo fingerprint lógico para
localização e extração. O pool de mapas usa três tarefas, uma por convenção;
a seção PL218 é processada como unidade para preservar contexto sequencial.
71 testes focados passaram, incluindo a negativa real de numeração fragmentada.
Os destinos de PL218 estão em `data/index_catalog/pl218_authors_targets_20261107_003/`,
com replay de um worker, verificação literal e integração separados. Foram
conferidos mais 6.181 spans em 2.209 arquivos nessa camada, sem divergências;
essas populações podem sobrepor-se às da primeira verificação.

Os hashes da verificação descrevem os dados e permitem comparar execuções;
não exigem que a imagem mantenha a mesma compressão. As versões de OCR e
Tesseract não foram necessárias nesta rodada.

## Resultado consolidado

| Métrica do catálogo experimental | Antes | Depois |
| --- | ---: | ---: |
| Registros candidatos | 391.051 | 393.468 |
| Registros com algum arquivo candidato | 355.761 | 362.750 |
| Registros sem arquivo candidato | 35.290 | 30.718 |
| Ligações registro–arquivo | 914.150 | 927.290 |

Ganho: **2.417 registros extraídos e 6.989 registros com novos destinos**, em
13.140 ligações adicionais. A população cresceu; o saldo de pendências não é
simplesmente o ganho de destinos. Os 273 volumes representados permanecem os
mesmos: esta rodada melhora volumes existentes, sem afirmar cobertura completa.

As integrações foram aditivas e idempotentes. A primeira conferiu por hash os
391.051 registros anteriores (exceto estado de localização) e as 914.150
ligações anteriores, sem mudanças. A segunda atingiu exclusivamente os novos
registros de PL218, ainda sem vínculos. Não houve inferência ou escrita canônica.

Próximo alvo delimitado: os cabeçalhos ausentes das referências explícitas de
PL218, aproveitando vizinhos e sequência editorial; depois remissões `vide`
e intervalos de tomos sem coluna. Não confundir esses casos com falha semântica
de embeddings. Em PL003, a maior parte da fila restante requer recuperar
contexto de tomo/`ibid.` e revisar atribuições da extração legada.
