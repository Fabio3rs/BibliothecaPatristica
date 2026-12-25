# PL217: recuperação mecânica de localizadores

Rodada de 2026-11-05, parser `literal-index-rows-v4`. Escopo restrito às 13
páginas de PL217 já delimitadas pelo experimento regional. Não altera o corpus,
os bancos de origem, os resolvedores nem as extrações anteriores. Nenhuma API.

## Regras implementadas

- Reconhecimento literal de `Suppl.`, `Supplem.`, `Supplement.`, `Supplementum`,
  `Append.`, `Appendix` e da quebra `Appen-` / `dix`.
- Separador de tomo por ponto, além de vírgula/espaço: `XIV. Append. 11.`.
- Preservação de `Registr. de imp.` sem inventar o componente `neg.` ausente.
- Continuação de um namespace entre linhas contíguas do mesmo bloco, quando a
  gramática completa começa na linha anterior: `Registr. de neg.` / `Imp. 26.`.
- Nenhuma junção através de linha em branco, bloco/coluna ou região editorial.
- Números isolados continuam residuais. Pares adjacentes que completariam um
  namespace produzem propostas separadas, com spans, hashes e
  `status=requires_layout_review`, `applied=false`. Não entram nas contagens de
  entradas ou de texto consumido. Não é evidência suficiente para aplicar a união.

Todo texto permanece literal; os números de epístola, tomo e suplemento não são
convertidos em páginas físicas. Pontuação suspeita como `XII, 115.:`, números
deslocados antes de outro incipit e tomos arábicos ambíguos permanecem pendentes.

## Resultado medido

Execução `5cf7dc035f8947869a1619698452839c`:
`data/index_entry_parser/epistle_variants_v4_002/`.
Banco experimental WAL: `data/index_entry_parser/epistle_variants_v4.sqlite`.

| Medida | Antes | Depois |
|---|---:|---:|
| Unidades candidatas | 2.987 | 3.000 |
| Caracteres residuais não brancos | 1.141 | 714 |
| Tokens numéricos residuais | 63 | 47 |
| Registros residuais do parser | 60 | 44 |

As 2.987 ocorrências anteriores preservam spans, literais e atribuição dos grupos
de referências. Houve 13 adições, nenhuma remoção e nenhuma mudança nesses campos.
Não foi observado consumo duplicado ou sobreposição editorial. Esta comparação
mede conservação mecânica; não certifica precisão/recall nem fidelidade à imagem.

Há ainda 13 propostas de continuidade em `continuation_proposals.jsonl`, nas
páginas físicas 593, 596, 597 e 600. Exigem conferência no fac-símile antes de
atribuir os números aos incipits. Não foram realizadas novas validações visuais
nesta rodada. Os 44 resíduos também incluem paginação e fragmentos: não são 44
verbetes necessariamente ausentes.

As 10 páginas de PG046 foram verificadas separadamente: 697 unidades e todos os
resíduos permanecem iguais à base atualizada após a correção humana de `optima`.
Evidência: `pg046_regression.json`. As 105 unidades do tipo grupo de parágrafo
continuam sem certificação de limites de verbetes. No recorte combinado de 23
páginas, há agora 3.697 unidades candidatas, 61 registros residuais, 4.497
caracteres residuais e 209 tokens numéricos residuais. Não é uma nova varredura
do corpus completo.

## Repetir

```bash
python scripts/reextract_regional_rows.py \
  --volume PL217 \
  --recovery data/index_entry_parser/orphan_recovery_all_004 \
  --baseline-db data/index_entry_parser/paragraph_rows.sqlite \
  --baseline-run e1a75d752efa4088a7b649c87e839f7a \
  --experiment-db data/index_entry_parser/epistle_variants_v4.sqlite \
  --workers 20 \
  --out data/index_entry_parser/epistle_variants_v4_proxima
```

Use um diretório de saída novo. A seleção explícita de PL217 é importante:
a fonte PG046/637 mudou após o inventário regional antigo. O executor rejeita
hashes desatualizados, em vez de reutilizar spans de outro texto. A conferência
separada de PG046/637 utiliza os spans atuais salvos em
`extraction_pending_after_optima_001/`.

Saídas: manifest, entradas, resíduos, comparações, propostas de continuidade,
resumo e relatório. `material_comparison` compara ocorrências por spans e
campos materiais, independentemente dos IDs regenerados a cada versão.

## Validação

142 testes passaram na suíte focada: parser literal, comparação de atribuição,
continuações permitidas/proibidas, versões OCR, conservação, recuperação de
regiões, comparação visual existente, cobertura e resumos. Nenhuma chamada paga.
Testes de proteção mantêm números soltos pendentes e verificam que a troca de
proprietário de uma referência é detectada mesmo sem mudar a contagem de entradas.

Próximos alvos: conferir as 13 propostas no fac-símile; investigar os números
deslocados em PL217/588–589; tratar os grandes grupos e continuações de PG046/635
sem promover parágrafos inteiros a verbetes únicos.
