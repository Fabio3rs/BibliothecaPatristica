# Consolidação mecânica e recuperação de fontes — 2026-11-05

Esta rodada reúne material já extraído e recuperações da campanha auditada. Não é uma nova varredura dos 407 volumes nem uma certificação de completude editorial. OCRs, bancos originais e resolvedores permanecem inalterados; não houve inferência paga.

## Resultado selecionado

Usar `data/index_entry_parser/recovered_consolidation_003/`. As execuções `_001` (exportação interrompida) e `_002` são intermediárias de desenvolvimento e não devem ser somadas nem selecionadas como resultado final.

| Medida | Quantidade |
|---|---:|
| Arquivos físicos selecionados | 480 |
| Volumes/partes representados | 48 |
| Unidades literais | 43.392 |
| Grupos de referências com proprietário literal | 45.541 |
| Referências com proprietário ainda não comprovado | 2 |
| Entradas lógicas de continuidade preservadas | 2 |
| Fragmentos dessas continuidades | 4 |
| Resíduos registrados | 3.002 |
| Unidades com texto interno ainda não atribuído a cláusula/referência | 456 |
| Páginas sem unidades candidatas | 36 |
| Páginas com defeitos conhecidos da fonte, preservadas como tal | 3 |

A decomposição das 43.392 unidades é **28.745 do parser anterior + 10.867 da campanha de recuperação + 3.780 das versões selecionadas de PG046/PL217**. Foram preteridas 122 propostas da campanha que incidiam em páginas com versões explícitas mais recentes. Elas continuam nos artefatos de origem, com a decisão registrada em `decisions.jsonl`.

Não somar 43.392 às contagens anteriores: são versões consolidadas das mesmas ocorrências. Cada grupo literal pode conter várias referências impressas; 45.541 não é uma contagem de destinos resolvidos.

Quanto à região: 39.419 unidades estão integralmente em um escopo regional candidato; 193 ocorrências anteriores estão fora das regiões auditadas e foram preservadas com esse estado explícito; 3.780 pertencem às versões locais selecionadas. A seleção local contém 23 páginas: 22 substituem páginas comparáveis da campanha e uma reinsere PG046/637 pela versão compatível com a correção `optima` feita no OCR.

Os 769 registros de PG046 e os 3.011 de PL217 foram preservados. As duas continuidades usam as decisões visuais anteriores e o mecanismo existente de `reference_claims`: consultar `effective_reference_groups` para não contar simultaneamente a referência física e sua montagem lógica. A leitura numérica dessas montagens conserva seu estado anterior, sem certificação nova.

## Implementação

`tools/indexing/recovered_index_consolidation.py` e `scripts/consolidate_recovered_indices.py` reutilizam:

- `structured_index_experiment`: seleção de uma versão por página, validação de spans, banco relacional, busca FTS e exportação;
- `index_conservation_audit.coverage`: recomputação dos caracteres regionais, exigindo igualdade com o resultado da campanha;
- `residual_recovery_campaign.residual_pieces`: resíduos efetivos nas regiões, inclusive páginas que não tinham resultado anterior;
- `index_extraction_recovery.assemble`: continuidades já revisadas, sem nova inferência.

As ocorrências são identificadas pela fonte, hash e intervalo. Repetições em posições distintas são preservadas. Uma sobreposição de propostas interrompe a consolidação; não há votação por quantidade nem escolha silenciosa entre versões. O contrato antigo de `reference_span` só recebe proprietário quando `text_raw` corresponde exatamente ao prefixo original antes da referência. Caso contrário, o literal e seu span ficam em `pending_reference_groups`.

Os dois casos pendentes são PL190/765 (`352`) e PL218/667 (`1245, 1248`). Não foi inventado um lema para esses fragmentos.

O banco de entrada experimental é aberto com `mode=ro` e `query_only`. O banco de saída só pode ser criado em diretório novo. O consolidado mantém os JSONs originais, flags de segmentação, metadados de qualidade e decisões de seleção. Foram adicionados índices SQL para exportar referências por cláusula e resíduos internos por unidade sem varreduras repetidas das tabelas.

### Executar novamente

```bash
python scripts/consolidate_recovered_indices.py \
  --campaign data/index_entry_parser/coverage_completion_001 \
  --override-selection data/index_entry_parser/pg046_clause_recovery_002/selection.json \
  --assembly-reviews data/index_entry_parser/profiles/pg046_logical_continuations_v1.json \
  --out data/index_entry_parser/recovered_consolidation_proxima
```

Saídas: `manifest.json`, `selection.json`, `decisions.jsonl`, `pages/*.json`, `logical_entries.jsonl`, `summary.json`, `report.md` e `structured/{index.sqlite,search_documents.jsonl,sample.json,sample.md,...}`. O resumo externo é o da consolidação completa; o resumo interno em `structured/` descreve a camada física antes da montagem lógica. A amostra de consulta tem seed 73 e 20 registros; ela não substitui uma auditoria independente do impresso.

## Recuperação de material ausente

A revisão dirigida está em `data/index_entry_parser/source_repair_visual_001/{proposals.json,report.md}`. Foram conferidos dois fac-símiles completos em resolução original e quatro verbetes curtos:

| Arquivo físico | Leitura visual | Referência literal |
|---|---|---|
| PL101/728 | Æthiopia quid significat in Scriptura | I, 766. |
| PG122/773 | Dacibyza | I, 544. |
| PG122/773 | Dadoa hæreticus | I, 514. |
| PG122/773 | Dagon Azoti idolum | I, 109. |

`source_repair_staging.py` valida novamente hashes das imagens, OCR atual, inventários e snapshots, além de todos os spans alternativos. A identidade da imagem é conferida contra o inventário original, independentemente da classificação escrita na proposta.

Resultado final em `data/index_entry_parser/source_repair_staging_002/`: **4 ocorrências, 9 leituras alternativas elegíveis e 4 grupos de referências**, em `repairs.sqlite` separado com WAL. Duas leituras de imagem com hash diferente foram excluídas como suporte. As duas leituras Tesseract semelhantes não são consideradas validações independentes.

Dacibyza tem `1` nos snapshots Tesseract e `I` na leitura visual. Ambos ficam registrados separadamente. Os offsets de uma transcrição visual pertencem explicitamente a `visual_transcription`; os offsets alternativos pertencem ao snapshot original. `current_span` permanece `null` porque o texto falta no OCR atual. Nenhum bbox foi usado para recortar imagens ou fabricar coordenadas.

```bash
python scripts/stage_index_source_repairs.py \
  --review data/index_entry_parser/source_repair_visual_001/proposals.json \
  --out data/index_entry_parser/source_repair_staging_proxima
```

Saídas: `repairs.sqlite`, `documents.jsonl`, `review.json`, `summary.json`. São propostas pesquisáveis, ainda separadas da seleção principal de ocorrências. Não acrescentar automaticamente essas quatro à contagem do consolidado.

Dalassenus foi documentado como continuidade entre colunas: início preservado em OCR alternativo e continuação no OCR atual. Essa ligação ainda não foi montada. Os defeitos de página não são marcados como resolvidos pela recuperação de apenas alguns verbetes.

## Validação e limites

125 testes focados passaram, incluindo: preservação de ocorrências repetidas, rejeição de sobreposição e fonte alterada, seleção explícita sem união de versões concorrentes, contabilização regional, referências sem proprietário, separação de offsets, leitura visual divergente, alteração de snapshots e imagem incompatível. Os SQLite finais passaram `quick_check` e verificação de chaves estrangeiras.

A validação mecânica não comprova que o OCR representa toda a página ou que a segmentação editorial esteja correta. As quatro leituras novas foram conferidas por assistente; não são revisão humana. Edições e destinos continuam não inferidos. A seleção regional e os metadados de seções ainda são candidatos — o número de seções da tabela SQL não mede as seções históricas completas.

Próximos alvos: recuperar o restante do trecho omitido de PG122/773; montar Dalassenus mantendo a proveniência entre fontes; conferir as duplicações de PL003/821 sem apagar automaticamente ocorrências; investigar os dois fragmentos sem proprietário. Depois, ampliar a auditoria visual independente de regiões completas, antes de usar semântica para localizar destinos.
