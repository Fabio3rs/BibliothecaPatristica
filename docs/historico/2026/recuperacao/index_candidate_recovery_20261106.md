# Recuperação mecânica de candidatos — 6 de novembro de 2026

Objetivo: referências pesquisáveis com arquivos candidatos e interpretações
alternativas. Não certifica links nem modifica OCR ou bancos canônicos.

## Alterações integradas

`tools/indexing/global_target_survey.py` mantém a seleção de fontes anterior:

- Flags de segmentação não impedem pesquisar listas numéricas simples. O número
  permanece `uninterpreted_numeric_token`, com namespace não confirmado; as flags
  originais acompanham o candidato.
- Números literais de cabeçalhos/rodapés sem sequência confirmada oferecem
  candidatos de menor peso. Não são inferidos pelo sufixo do arquivo. Números do
  corpo não entram no mapa genérico; arquivos físicos duplicados ficam pendentes.
- Mapas de seção têm precedência. `Leo` não vira implicitamente paginação Migne
  ou Petropolitana; namespace sem mapa permanece explicitamente pendente.
- Início conhecido com limite final desconhecido preserva o arquivo inicial.
  `range_start_only` não significa cobertura do intervalo inteiro. Marcadores
  iniciais concorrentes produzem alternativas.

Gramáticas novas são fallback das interpretações existentes:

| Perfil | Algoritmo | Evidência editorial |
| --- | --- | --- |
| PG110/661–665 | [Página/linha](../pg/pg110_page_line_candidates.md), listas, `Nota`, `Leo` | Nota de PG110/660; a primeira parte de 660 é outro índice |
| PL010, perfil Verona | [Tomo/página](../../../indices/recuperacao/tome_candidates.md), listas, qualificadores, cláusulas | Nota de PL010/462; I→PL009, II→PL010 pelo mapa documentado |
| PO022, perfil de fascículo | [Localizadores PO](../po/po_locator_candidates.md), subscritos/notas/extremos | Convenção e colchetes dentro do fascículo |
| PO015, catálogo de nomes | Página-base apesar de linhas incertas; cabeçalhos sem sequência | Catálogo e mapa de fascículo existentes |

Tomos III+ e colunas A–D também são suportados pelo novo módulo, mas não ganham
mapas automaticamente. O ensaio PL003 do subagente não virou um mapa global.

Cada referência recuperada usa seu próprio span e proprietário local na auditoria
lexical; o span do grupo antigo também é preservado. Offsets são Unicode no OCR
inalterado. Alternativas de namespace/agrupamento não são novas referências
impressas. Proprietários locais permanecem candidatos, com incerteza explícita.

No ranking, o peso numérico cai pela metade sem sequência e novamente pela metade
para interpretação alternativa. Evidência lexical pode mudar a ordem; são pesos
heurísticos, não probabilidades. Não há descarte por limiar de similaridade.

## Reprodução

Use diretórios de saída novos. Entradas somente para leitura, saídas SQLite WAL.

```bash
python scripts/survey_global_index_targets.py --workers 20 \
  --out data/index_entry_parser/global_targets_20261106_003
python scripts/compare_index_target_surveys.py \
  --before data/index_entry_parser/global_targets_20261106_002 \
  --after data/index_entry_parser/global_targets_20261106_003 \
  --out data/index_entry_parser/global_targets_diff_003
python scripts/catalog_po015_names.py \
  --baseline data/index_entry_parser/global_targets_20261106_002 \
  --out data/index_catalog/po015_names_003
python scripts/audit_global_index_lexical.py --workers 20 \
  --survey data/index_entry_parser/global_targets_20261106_003 \
  --catalog data/index_catalog/po015_names_003 \
  --out data/index_catalog/global_lexical_versions_003
python scripts/index_candidate_search.py build \
  --survey data/index_entry_parser/global_targets_20261106_003/survey.sqlite \
  --audit data/index_catalog/global_lexical_versions_003/audit.sqlite \
  --out data/index_catalog/search_candidates_002
python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --query 'Aaron' --limit 20 --candidate-limit 20
python scripts/index_candidate_search.py evaluate \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --reviews docs/data/po015_lexical_visual_review_v1.json \
  --out data/index_catalog/search_candidates_002/review_metrics.json
```

## Primeira execução da integração

407 volumes/partes, 288.278 OCRs, 20 workers, zero erro de worker ou perfil.
População selecionada inalterada: 273.360 unidades, 273.103 grupos de referências,
3.470 páginas. Não é nova extração integral: permanecem 86 volumes sem extração
selecionada, 18 fontes alteradas/ausentes e quatro resultados anteriores com erro.

| Medida | Antes | Depois |
| --- | ---: | ---: |
| Grupos com algum arquivo | 131.271 | 207.499 |
| Interpretações com algum arquivo | 154.355 | 252.882 |
| Grupos aguardando segmentação/notação | 72.199 | 24.856 |
| Grupos pendentes nos perfis | 1.328 | 654 |
| Referências PO015 com algum arquivo | 313 | 335 |

Comparação por fonte, hash, span e conteúdo literal: **76.228 grupos ganharam seu
primeiro candidato**; nenhum perdeu todos os arquivos e nenhum arquivo candidato
anterior foi removido de seu grupo. Zero adição/remoção de grupos-fonte. São
495.505 pares grupo/arquivo acrescentados, incluindo alternativas, não referências
impressas novas. Evidência em `global_targets_diff_003/{summary.json,by_volume.csv,changes.jsonl}`.

Essas medidas são de recuperação de candidatos, não de acerto. Cabeçalhos podem
conter números de colunas, páginas ou tomos; o mapa genérico é uma peneira. A
amostra PO015 é pequena e dirigida, revisada pelo assistente; não estima precisão
global nem substitui ouro humano. Recall@K, Precision@K, MRR e cobertura precisam
continuar explicitando os denominadores e a origem da revisão.

## Correção localizada após revisão visual

A conferência adicional de PG110/663 mostrou `879, 900, 17` e
`Leo 232, 734, 4` impressos. A gramática v2 preserva alternativas página 900/linha
17 e página 734/linha 4, além da interpretação anterior. O teto 99 de linhas é
uma heurística explícita, não uma regra editorial comprovada. Proprietários com
números residuais recebem aviso; marcadores `Cedreno`, `Ced.` e `Cedr.` usam
namespace externo `cedrenus`, ainda sem mapa.

PG110 foi reexecutado isoladamente em `pg110_candidate_patch_001`. O consolidado
final é `global_targets_20261106_004`, comparado à baseline `_002` em
`global_targets_diff_004`: **207.498 grupos com candidatos, 76.227 ganhos de
primeiro candidato, zero perda dos candidatos da baseline**. Um grupo que havia
ganhado candidato em `_003` voltou a pendente pela identificação explícita da
remissão a Cedreno, evitando aplicar Petropolitana a essa referência externa.

Para incorporar uma reexecução sem reler todo o corpus:

```bash
python scripts/survey_global_index_targets.py --volume PG110 --workers 1 \
  --out data/index_entry_parser/pg110_candidate_patch_001
python scripts/merge_index_candidate_campaign.py --kind survey \
  --baseline data/index_entry_parser/global_targets_20261106_003 \
  --override data/index_entry_parser/pg110_candidate_patch_001 \
  --out data/index_entry_parser/global_targets_20261106_004
python scripts/audit_global_index_lexical.py --workers 1 \
  --survey data/index_entry_parser/pg110_candidate_patch_001 \
  --catalog data/index_catalog/po015_names_003 \
  --out data/index_catalog/pg110_lexical_patch_001
python scripts/merge_index_candidate_campaign.py --kind lexical \
  --baseline data/index_catalog/global_lexical_versions_003 \
  --override data/index_catalog/pg110_lexical_patch_001 \
  --out data/index_catalog/global_lexical_versions_004
```

O consolidado cria sua própria base e links simbólicos aos diretórios por volume,
preservando os artefatos originais. Mantenha os diretórios base/override disponíveis.
`config.json` registra a origem de cada volume e as duas configurações. A exportação
final de busca deve usar os dois bancos `_004` acima.

Ganho nos perfis documentados (linhas de interpretação com arquivos; alternativas
incluídas, não contagem de entradas impressas):

| Perfil | Antes | Consolidado final |
| --- | ---: | ---: |
| PG110 | 114 | 675 |
| PL010/Verona | 138 | 513 |
| PO022 | 486 | 633 |

No PG110, grupos pendentes de notação caíram de 267 para quatro; PL010, de 851
para 629; PO022, de 104 para zero. As indefinições em subscritos e linhas continuam
registradas, mesmo quando o arquivo da página já está disponível.

Uma ausência de lema pesquisável não apaga destinos numéricos: o exportador
recupera essas evidências do survey, mantém o texto literal da referência e marca
`lexical_query_missing`. Isso permite navegação pela referência sem inventar lema.

Testes focados: **115 passaram**, cobrindo gramáticas, regressões negativas,
preservação de spans/proprietários, seleção somente leitura, candidatos fracos,
ranking, comparação por ocorrência e substituição explícita de volume.

## Auditoria lexical concluída

Os 407 volumes concluíram sem falhas. O consolidado
`data/index_catalog/global_lexical_versions_004` inclui 303.432 linhas de
interpretação/auditoria, incluindo a substituição explícita do catálogo PO015.

| Evidência lexical por interpretação | Baseline | Consolidado |
| --- | ---: | ---: |
| Algum apoio lexical, inclusive primeira palavra | 37.879 | 74.584 |
| Apoio ao rótulo completo | 2.105 | 7.480 |
| Apoio apenas à primeira palavra | 35.774 | 67.104 |

O apoio ao rótulo completo pode ser exato, normalizado ou fuzzy. Não certifica
identidade da pessoa ou atribuição editorial. Os denominadores mudaram com a
recuperação de candidatos; esta tabela não mede precisão comparável.

As versões históricas foram consultadas em modo somente leitura: 216.645 leituras
alternativas pesquisáveis, 56.548 iguais ao OCR atual e 1.406 em formato não
suportado nesta auditoria. As contagens são somas por volume auditado; a mesma
versão de destino pode participar de mais de um volume de origem.

## Catálogo final pesquisável

Saída: `data/index_catalog/search_candidates_002/search.sqlite`, construída com
os bancos consolidados `_004`. Todos os arquivos candidatos exportados existiam
no momento da exportação.

| Catálogo | Baseline `_001` | Novo `_002` |
| --- | ---: | ---: |
| Itens pesquisáveis (incluem interpretações alternativas) | 317.740 | 333.249 |
| Itens com algum destino | 154.668 | 252.533 |
| Itens somente com fonte do índice | 163.072 | 80.716 |
| Pares item/arquivo navegáveis | 196.519 | 689.677 |

Foram preservados 3.903 itens com arquivos numéricos e sem lema pesquisável.
104.081 itens têm mais de um candidato; 177.949 itens com destino não têm apoio
lexical. A maior cobertura inclui candidatos fracos e ambíguos, devidamente
sinalizados. O denominador permanece uma população experimental selecionada,
não todos os verbetes impressos do corpus.

As oito consultas da amostra visual dirigida PO015 mantiveram o destino esperado
em primeiro lugar: Recall@1=1, MRR=1, cobertura=1. Precision@1=1; usando denominador
fixo K, Precision@5=0,2, @10=0,1 e @20=0,05, pois cada consulta dessa amostra tem
um único candidato. Não extrapolar esses números para os candidatos globais novos.
Resultados completos: `review_metrics.json`; consulta real testada:
`search_example_aaron.json`; diagnóstico de pendências: `destination_gaps.json`.

```bash
python scripts/index_candidate_search.py build \
  --survey data/index_entry_parser/global_targets_20261106_004/survey.sqlite \
  --audit data/index_catalog/global_lexical_versions_004/audit.sqlite \
  --out data/index_catalog/search_candidates_002

python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --query 'Ἀαρών' --limit 20 --candidate-limit 20
```
