# Consolidação numérica e de ibid. — 2026-11-07

Os candidatos foram incorporados ao catálogo experimental ativo
`data/index_catalog/consolidated_search_20261106_001/search.sqlite`, sem criar
outra cópia integral. OCR e bancos de origem não foram modificados.

| Medida | Antes | Depois |
| --- | ---: | ---: |
| Registros pesquisáveis | 378.043 | 378.043 |
| Com arquivo candidato | 298.379 | 343.387 |
| Sem arquivo candidato | 79.664 | 34.656 |
| Ligações registro–arquivo | 802.621 | 884.746 |
| Cobertura de candidatos | 78,93% | 90,83% |

Ganhos sem sobreposição: **42.177 itens** pela paginação estimada e **2.831**
pela herança. Foram acrescentadas **82.125 ligações**. Contagens incluem
interpretações alternativas; não são verbetes únicos nem medidas de acerto.
Preservaram-se 94 propostas de ligação ao próprio arquivo do índice fora da
lista de destinos; em 29 itens essas eram as únicas opções.

Resultados: `data/index_catalog/numeric_ibid_merge_20261107_001/`, com
`summary.json`, `report.md` e a fila completa `pending.csv`.
O relatório geral e `verification.json` do catálogo também foram atualizados.

## Algoritmo e proveniência

Implementação: `tools/indexing/search_recovery_merge.py`.

1. Abre as recuperações somente para leitura, verifica o catálogo de origem e
   registra hashes dos insumos. São identificadores de execução, não exigências
   de identidade binária entre versões do OCR.
2. Compara arquivo-fonte, rótulo e referência com a ocorrência atual. Atribuições
   alteradas ficam como evidência incompatível, sem transferir o destino para
   outro verbete. Avisos de span/hash do OCR não impedem oferecer candidatos.
3. Preserva todas as propostas em `recovery_candidate_support`, inclusive as
   inelegíveis, e os contextos em `recovery_item_context`. JSON comprimido sem
   perda, legível com `experiment_json` via `entry_parser_bulk.readonly`.
4. Acrescenta pares em `candidate_storage` e origens em `candidate_origins`.
   Interpretações navegáveis anteriores continuam intactas; novo suporte ao
   mesmo par fica separado. Arquivos ausentes ou iguais à fonte não contam como
   destinos recuperados.
5. Score numérico `9 + 1/(rank+1)` preserva a ordem do estimador, abaixo do score
   10 de uma coincidência numérica direta. Não mistura os scores internos do
   estimador com os lexicais. `ibid.` conserva seu score e incertezas.
6. Aplica tudo numa transação SQLite: falhas desfazem a importação inteira.
   A chave `metadata.recovery_merge:<id>` permite repetir sem duplicar ganhos.

## Reexecução

```bash
python scripts/merge_index_recovery_candidates.py \
  --plan docs/fixtures/index_rebuild/merge_numeric_ibid_20261107.json \
  --out data/index_catalog/numeric_ibid_merge_20261107_001

python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite

python scripts/consolidate_index_search.py verify \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

A repetição foi executada: contagens e ID permaneceram iguais. Insumos alterados
geram nova identidade e acrescentam evidência, preservando a anterior. Hipóteses
antigas não são removidas automaticamente; para reconstrução limpa, recriar o
catálogo e as camadas na ordem documentada.

Para regenerar as camadas, executar **antes da consolidação**, sobre o catálogo
reconstruído ainda com a fila original de pendências:

```bash
python scripts/recover_estimated_page_candidates.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --all-volumes --workers 20 --window 4 \
  --works-db data/patristic_indices.db \
  --estimator-db data/editorial_page_estimator.db \
  --corpus-root teste --out data/index_catalog/estimated_pages_rebuilt

python scripts/recover_index_editorial_relations.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --catalog-context --only-ibid \
  --estimator-candidates data/index_catalog/estimated_pages_rebuilt/candidates.sqlite \
  --out data/index_catalog/ibid_rebuilt
```

Depois ajustar os caminhos dos insumos na receita e executar o merger.
Executar o estimador sobre o catálogo já atualizado examina somente os pendentes
restantes; não reproduz a população de 79.664 itens. A reconstrução integral da
base a partir do OCR continua com as dependências registradas em
[Regeneração das campanhas](../../../indices/catalogo/index_campaign_regeneration.md).

## Fila atual

| Rota mecânica | Itens |
| --- | ---: |
| Numeração interna/especializada | 10.837 |
| Contexto romano | 9.593 |
| Número sem candidato no mapa | 7.400 |
| Herança editorial | 4.430 |
| Notação sem parser | 2.122 |
| Mapa específico da coleção | 213 |
| Somente propostas inelegíveis | 29 |
| Intervalos | 25 |
| Sem número extraído | 5 |
| Tokens página/linha ausentes | 2 |
| Total | 34.656 |

São rotas do recuperador, não diagnósticos de erro no impresso/OCR. Maiores filas:
PL062 (2.453), PL015 (2.115), PG058 (2.113), PL098 (1.851), PL003 (1.746) e
PG043 (1.660). Não incluem material ainda sem extração.

Os 8.239 candidatos das novas gramáticas PG104/PL217 não foram somados nem
inseridos nesta importação. Reconciliar essas ocorrências e conectá-las aos
mapas internos/livro–epístola permanece como próxima etapa.

## Verificação

- Zero IDs ou pares anteriores perdidos contra as bases disponíveis.
- Todos os 82.125 pares elegíveis presentes; zero arquivos navegáveis ausentes.
- `quick_check=ok`; 378.043 linhas FTS; repetição sem duplicatas.
- Busca exercitada: `Caviniacum a S. Remigio maledictum` (PL135) retorna o
  físico 031 como candidato de paginação estimada.
- 64 testes distintos focados passaram, incluindo rollback, idempotência,
  preservação de alternativas, atribuição alterada e suporte ausente.

Não houve inferência nem nova revisão visual de destinos nesta rodada.
