# Catálogo de busca experimental consolidado

A campanha de 2026-11-06 materializa as camadas de busca em um banco experimental,
sem alterar `ocr_versions.db`, `tesseract.db`, os OCRs ou os catálogos de origem.
O objetivo é disponibilizar registros com candidatos físicos e incertezas explícitas.
Uma coincidência numérica não certifica edição, paginação ou associação editorial.

## Reprodução

Os comandos abaixo recompõem camadas já materializadas. Para o estado da
regeneração a partir do OCR, receitas verificadas e dependências ainda existentes,
consulte [Regeneração das campanhas](index_campaign_regeneration.md).

```bash
python scripts/consolidate_index_search.py consolidate \
  --base data/index_catalog/search_candidates_002/search.sqlite \
  --relations data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --relations data/index_catalog/pl217_epistle_destinations_007/relations.sqlite \
  --relations data/index_catalog/pl027_chronicle_destinations_005/relations.sqlite \
  --supplement data/index_catalog/context_repairs_global_002/search.sqlite \
  --supplement data/index_catalog/historical_source_reconciled_002/search.sqlite \
  --out data/index_catalog/consolidated_search_20261106_001

python scripts/consolidate_index_search.py localize \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 --workers 20

python scripts/recover_index_editorial_relations.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --out data/index_catalog/consolidated_relations_20261106_001 --catalog-context

python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/consolidated_relations_20261106_001/relations.sqlite

python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite

python scripts/consolidate_index_search.py verify \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

`consolidate` exige diretório novo. Para outra campanha, altere os dois diretórios
novos nos comandos. `localize` retoma apenas os itens sem registro em
`localization_results`. Após mudar OCR, gere outra campanha e atualize também os
insumos afetados: repetir o comando sobre resultados concluídos não revalida OCR.

## Busca

```bash
python scripts/index_candidate_search.py search \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --query 'Rachel' --limit 10
```

Não é necessário fornecer overlays ou suplementos à busca deste banco. A FTS é
reconstruída a partir dos rótulos corrigidos: o rótulo concatenado antigo não
continua gerando hits. O texto original permanece nos bancos de origem e nos
metadados dos reparos.

## Regras e proveniência

- Substituições exigem ID, rótulo, referência e fonte iguais ao predecessor declarado.
  Substituições concorrentes são rejeitadas.
- A união preserva cada par registro–arquivo. Evidências concorrentes são rastreáveis
  em `candidate_origins`; a representação principal prefere candidato navegável e
  maior score. Os scores são heurísticos, não probabilidades.
- `item_origins` distingue base, substituição e adição. As fontes permanecem somente leitura.
- A fila inicial contém apenas registros novos/corrigidos ainda sem candidato.
- `localization_results` registra referências literais, spans, namespaces pendentes,
  mapas tentados, alternativas históricas/visuais já existentes e abstenções.
- Coincidências genéricas no mesmo volume são apresentadas como aproximações;
  contexto romano é preservado e nunca vira implicitamente um vínculo tomo→volume.
- Mudança do hash global não impede uso de evidência literal local intacta;
  referência/proprietário ou marcador alterado exige nova recuperação local.
- A atualização de relações mantém grupos intermediários como barreiras, usa owners
  reparados e não transmite números antigos isolados cujo contexto romano foi restaurado.
- Os destinos existentes são preservados como candidatos. Quando o owner mudou,
  seus metadados indicam que a evidência de destino antecede o reparo; não se afirma
  que ela foi reconfirmada lexicalmente.

## Armazenamento e métricas

SQLite em WAL. `items`, `items_fts`, `metadata`, `candidate_origins`,
`item_origins`, `localization_queue` e `localization_results` são tabelas normais.
A evidência JSON dos candidatos usa compressão zlib sem perda em
`candidate_storage`; a view `candidates` mantém as colunas esperadas pelos leitores.
Para ler `candidate_json`, use `tools.indexing.entry_parser_bulk.readonly(path)`
ou registre `tools.indexing.experiment_storage.register_json_storage(connection)`.
Consultas SQL externas que tentam decodificar a view precisam da função
`experiment_json`; a CLI de busca e os recuperadores já a registram.

`baseline.json`, `relocalization.json`, `relations_refresh.json`, `summary.json`,
`by_volume.csv` e `report.md` documentam cada etapa. O relatório registra o aumento
do denominador quando suplementos adicionam registros. Cobertura mede presença de candidato físico,
sem equivaler a precisão editorial, recall de verbetes ou Recall@K. Essas métricas
continuam dependendo de amostras revisadas e não são inferidas das contagens.

## Resultado da execução de 2026-11-06

Os 337.930 registros foram preservados. A fila de 10.137 itens foi processada com
20 workers: 3.792 ganharam candidatos físicos (3.717 adições e 75 substituições).
A atualização de relações examinou 6.317 grupos e acrescentou outros 47 itens.

| Métrica | Baseline consolidado | Após recuperação |
| --- | ---: | ---: |
| Registros com candidato físico | 271.174 | 275.013 |
| Registros sem candidato físico | 66.756 | 62.917 |
| Cobertura de candidatos | 80,25% | 81,38% |
| Ligações registro–arquivo | 734.598 | 744.101 |

Maior ganho direto por volume: PG110 (837), PL128 (795), PG002 (214) e PL143
(170). Esses valores medem candidatos, sem afirmar que as correspondências
genéricas foram confirmadas. Dos 5.456 itens antigos reparados, apenas 75 ganharam
candidato na localização direta; a maior parte do ganho veio de cláusulas antes
não localizadas. Esse contraste ajuda a direcionar o próximo esforço aos mapas
editoriais/contextos que continuam pendentes.

Verificação: nenhum ID ou par registro–arquivo anterior perdido; todos os arquivos
marcados navegáveis existem; `quick_check=ok`; FTS com 337.930 registros.
77 testes focados passaram e a busca CLI foi exercitada no banco consolidado.
`data/index_catalog/current_search.json` registra o catálogo ativo deste experimento.
Nenhuma inferência paga, alteração de OCR ou escrita no banco principal.

A primeira tentativa de cópia integral excedeu o espaço disponível e foi removida
antes da reconstrução comprimida. Nenhum experimento de origem foi removido.

## Atualização: recuperação dos volumes antes ausentes

Na rodada seguinte, foram incorporados 38.920 registros em 30 volumes adicionais.
O catálogo ativo contém agora 376.850 registros em 257 volumes: 293.288 com
candidatos físicos e 83.562 sem candidato. São 791.933 ligações registro–arquivo.
Os 18.275 novos registros com destino usam coincidências aproximadas de cabeçalhos,
sem confirmação editorial. Os denominadores aumentaram; isso explica a redução
da cobertura percentual para 77,83% apesar do aumento absoluto de candidatos.

Procedimentos, avisos editoriais, revisão de PO003 e fila restante:
[`unrepresented_index_regions.md`](../../historico/2026/catalogo/unrepresented_index_regions.md).
O comando `add-supplement` atualiza o banco incrementalmente. A opção explícita
`--refresh-unlinked` revisa metadados de ocorrências regionais literais idênticas
sem candidatos, mantendo `item_revision_history`; candidatos anteriores são
preservados. Relocalizações anteriores permanecem em `metadata` com chaves
`relocalization_history:*`.

## Atualização: candidatos numéricos e ibid. (2026-11-07)

O catálogo ativo passou a **343.387 registros com candidatos** e **34.656 sem
candidato**, mantendo 378.043 registros totais. Foram incorporados 45.008 itens
antes pendentes e 82.125 ligações, com proveniência e alternativas preservadas.
Cobertura de candidatos: **90,83%**, sem equivaler a acerto certificado.

Receita, fila atual, critérios de ranking e reconstrução:
[Consolidação numérica e de ibid.](../../historico/2026/recuperacao/index_numeric_ibid_consolidation.md).
O verificador também confere os pares elegíveis em `recovery_candidate_support`.
