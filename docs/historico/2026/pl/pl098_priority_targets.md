# PL098: localização por números internos da edição Cenni

`tools/indexing/pl098_priority_targets.py` reconstrói dois mapas mecânicos separados, sem modificar OCR, banco canônico ou catálogo. O destino principal é o arquivo OCR físico. Não há inferência paga ou certificação semântica automática.

## Convenção documentada

A abertura física 223 do primeiro índice diz: `Numeri hujus indicis respondent numeris crassiioribus in textu insertis.` A abertura física 441 repete a instrução com `crassioribus`. O romano I/II identifica tomos da edição Cenni reproduzidos **dentro de PL098**, não dois volumes PL e não colunas Migne.

- Seção `259e710d3f1ab9578674a55e`: referências extraídas nas físicas 223–229, corpo alvo 31–223.
- Seção `239c5e711775e66e16e76303`: referências extraídas nas físicas 441–450, corpo alvo 248–441.
- A função `eligible` exige ID da seção, volume, faixa da fonte e namespace `internal_text_number`; números incidentais de outras seções não ativam o localizador.

A [fixture portátil](../../../fixtures/index_rebuild/pl098_cenni_internal_targets.json) preserva quotes, spans, caminhos reais e exemplos. Foram inspecionados os fac-símiles 031, 441 e 417. Em 417 aparecem os números grandes 467–469 e a nota sobre Einsidlen; esse exemplo confirma a utilidade da localização por **arquivo**, mesmo sem certificar um intervalo de texto.

## Algoritmo e limites

1. Identificar arquivos por número físico, rejeitando identidades duplicadas.
2. Reancorar literalmente as aberturas `ADMONITIO.` e `DISSERTATIO.`; recortar a última página na linha `INDEX`, preservando o corpo anterior. As notas explicativas são evidência do namespace.
3. Reutilizar `cedrenum_internal_targets.numeric_occurrences` e `sequence_anchors`: números arábicos do texto principal, excluindo parênteses/colchetes; cadeia crescente longa, com saltos numéricos e físicos limitados. Fontes não preservam de forma confiável a espessura das letras, portanto isso continua sendo evidência candidata.
4. Reutilizar `numeric_candidates`: marcador reconhecido e possíveis páginas de continuação; na ausência do marcador, intervalo físico limitado por âncoras anteriores/posteriores. Nenhuma extrapolação além das âncoras.
5. Preservar todas as referências numéricas de uma lista e as alternativas físicas com evidência individual.

A exclusão dos preliminares é essencial: tabelas e enumerações nas físicas 29 e 234–247 produzem cadeias de números pequenos que não pertencem ao mapa deste índice. Há teste negativo para esse caso.

`ibid.` sem evidência prévia não é adivinhado. `seq./seqq.` mantém seu início localizável, mas sua extensão aberta conta separadamente como pendente. Números fora do mapa não são corrigidos por semelhança: exemplos 545,571 no tomo I, cujo corpo termina em 526, podem resultar de OCR/extração e requerem reconciliação posterior. Datas absorvidas pelo parser, como 1220 e 1463, tampouco viram páginas.

## Avaliação em 2026-11-07

Leitura readonly do catálogo `data/index_catalog/consolidated_search_20261106_001/search.sqlite`, antes da integração pelo runner:

| Tomo Cenni | Registros | Com candidato | Sem candidato | Ligações |
| --- | ---: | ---: | ---: | ---: |
| I | 743 | 710 | 33 | 1.217 |
| II | 1.109 | 1.058 | 51 | 1.715 |
| Total | 1.852 | 1.768 | 84 | 2.932 |

São 1.704 registros com todos os localizadores contabilizados e candidatos, 64 parciais e 84 sem candidato. Os 84 se dividem em 34 com `ibid.` sem herança comprovada, 46 com números acima do máximo do respectivo namespace e quatro abaixo da primeira âncora disponível. Não ficaram lacunas internas sem intervalo candidato nesta população. Não são métricas de precisão/recall editorial. A contagem inclui o único registro que já tinha destino no catálogo; o runner de integração deve medir o ganho efetivo sobre as pendências, sem sobrescrever vínculos anteriores.

## Reprodução

```bash
.venv/bin/python -m pytest -q tests/test_pl098_priority_targets.py tests/test_cedrenum_internal_targets.py
```

18 testes passaram. Interface: `build_map(Path('.'))`, `eligible(metadata)`, `locate(metadata, map)` e `diagnose(metadata, map)`. Todos os dados derivam dos arquivos OCR atuais e das faixas/notices documentadas; qualquer alteração não relacionada ao texto das evidências não exige hash antigo. Uma abertura removida ou alterada produz erro explícito para reavaliar a fronteira, sem inventar uma substituição.
