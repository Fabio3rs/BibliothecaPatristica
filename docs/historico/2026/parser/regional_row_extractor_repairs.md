# Correções mecânicas após a auditoria de conservação

Rodada de 2026-11-05. Somente experimentos; nenhum OCR, registro canônico ou
destino foi alterado. Nenhuma inferência foi executada.

## Formatos corrigidos

`tools/indexing/entry_parser_literal_rows.py` implementa dois perfis opt-in:

- PG046: entradas analíticas em linhas OCR, com tomos romanos, listas separadas
  por ponto e vírgula, `et seqq.`, `ibid.` e subdivisões A–D.
- PL217: incipits de epístolas, preservando romano/número, `Suppl.`, `Registr.
  ad/de neg. imp.` e `Append.` como localizadores literais. Não presume que
  o número da epístola seja uma página.

Os limites vêm das regiões candidatas recuperadas, não do primeiro cabeçalho
que contenha `ORDO RERUM`. O código reutiliza leitores de blocos, spans/hashes,
comparador e armazenamento experimental existentes. Não altera os perfis antigos
PG069/PO, nem os resolvedores de produção.

Cada unidade conserva `entry_raw`. `reference_groups` contém o localizador,
`owner_text_raw`, `owner_span` e o próprio span, todos sobre o OCR original.
Em `Quies ... II, 203, A. Quiete ... I, 127, D.`, as duas cláusulas continuam
no mesmo parágrafo, mas cada referência conserva seu proprietário local.
Não há transferência automática de referência, herança de tomo ou conversão
de edição. Com vários grupos, `references_raw` e `reference_span` ficam nulos:
consumidores precisam ler `reference_groups`, não achatar a sequência.

O auditor de conservação foi adaptado para verificar esses grupos e seus
proprietários. Números isolados/deslocados ficam em resíduos. Repetições de
um incipit em ocorrências distintas continuam sendo registros distintos.

## Cabeçalhos e páginas mistas

`orphan_index_recovery.py` usa equivalências explicitamente auditadas e limitadas
ao volume para PL218/XXV e PL219/CXIX e CXXII. A origem das equivalências é
`data/index_entry_parser/coverage_visual_audit_001/fragmentation.json`.
Não há similaridade livre entre títulos nem igualdade automática entre ordinais.

Na página mista, o cabeçalho do próximo índice não é atribuído ao fragmento
anterior. `SERIES TERTIA` encerra o fragmento precedente. Uma abertura explícita
com `MONITUM` sobre o próprio índice é preservada mesmo sem referências materiais
naquela região; isso permite encontrar a abertura em PL219/666.

Resultado em `data/index_entry_parser/header_recovery_v2_001/`:

| Volume | Regiões anteriores | Regiões agora | Extensões físicas candidatas |
|---|---:|---:|---|
| PL218 | 14 | 1 | 653–672, somente o prefixo de 672 |
| PL219 | 9 | 2 | 666–677 e 684–688, com limites internos |

As 3.464 associações antigas foram preservadas. Foram examinados 38 arquivos.
PL218 ainda tem abertura desconhecida. As duas aberturas de PL219 são candidatas
com evidência explícita, não certificação automática de toda a região.
Os formatos CAPUT/TITULUS dessas regiões ainda não ganharam parser especializado
nesta rodada: a correção aqui é de continuidade regional.

## Reextração e comparação

Execução final: `data/index_entry_parser/regional_rows_004/`, run
`a351f3e12cf64e98891281e40364234b`, 20 workers, 23 páginas de PG046/PL217.
Banco separado: `data/index_entry_parser/regional_rows.sqlite`, SQLite WAL.
Baseline: `1dfc8043e93e40a1b773d32824d8364e` em `experiments.sqlite`, aberto readonly.

| Medida | Antes | Depois |
|---|---:|---:|
| Unidades candidatas | 1.233 | 3.579 |
| Caracteres não brancos consumidos | 67.975 | 120.264 |
| Caracteres residuais | 67.313 | 15.024 |
| Tokens numéricos dentro de grupos de referência | 1.278 | 8.577 |
| Tokens numéricos dentro de entradas, fora dos grupos | 3.082 | 23 |
| Consumo duplicado / sobreposições | 0 | 0 |

Esses números não são precisão/recall nem número de referências interpretadas.
Nove páginas não existiam no run anterior: nelas, os resíduos caíram de 50.180
para 609 caracteres. Nas mesmas 14 páginas presentes nas duas execuções, os
resíduos passaram de 17.133 para 14.415. A maior parte do ganho de consumo vem
da cobertura das páginas anteriormente ausentes, não apenas da nova gramática.

Comparação contra transcrições visuais independentes anteriores, com hashes
conferidos (leituras por agente, não gold humano):

- PG046/636, seção Q: cinco parágrafos de leitura segura agora têm limites
  exatos; antes nenhum tinha. Uma leitura numérica incerta segue excluída.
  O fac-símile integral foi reaberto nesta rodada para conferir a disposição.
- PL217/589, coluna esquerda: 54 ocorrências coincidem exatamente com a leitura
  visual e com o OCR. Há 21 divergências/omissões do OCR e nove leituras incertas.
  O parser não inventa o incipit ausente correspondente ao `6.` isolado.

Persistem 63 alertas de múltiplos começos internos, quatro de densidade numérica
e 23 de número antes do grupo. Nenhum span inválido ou proprietário fora da
entrada foi encontrado. Alertas podem representar cláusulas legítimas; não são
uma contagem de erros confirmados.

## Uso

```bash
python scripts/reextract_regional_rows.py \
  --recovery data/index_entry_parser/orphan_recovery_all_004 \
  --baseline-run 1dfc8043e93e40a1b773d32824d8364e \
  --volume PG046 --volume PL217 --workers 20 \
  --out data/index_entry_parser/regional_rows_proxima
```

O diretório de saída deve ser novo. São gravados `manifest.json`, `entries.jsonl`,
`residuals.jsonl`, `comparisons.jsonl`, `summary.json` e `report.md`, além do run
no SQLite experimental. `visual_comparison.json` é produzido separadamente por
`scripts/compare_index_visual_reference.py`. A CLI rejeita usar os bancos de
entrada como saída e não invoca agentes, modelos ou importadores canônicos.

Para repetir somente a recuperação dos cabeçalhos:

```bash
python scripts/recover_orphan_index_regions.py \
  --orphan-manifest data/index_entry_parser/discovered_parser_region_audit_002/orphan_index_pages.jsonl \
  --parser-run 1dfc8043e93e40a1b773d32824d8364e \
  --volume PL218 --volume PL219 --workers 20 \
  --out data/index_entry_parser/header_recovery_proxima
```

## Limites e próximos reparos

PG046/635 e 637 usam quebras tipográficas e várias hifenizações: esses blocos
ficam explicitamente em resíduos, pois a gramática por linha não prova seus
limites de parágrafo. Linhas simples continuadas recebem sinalização de revisão;
não há união automática entre colunas ou páginas. Propostas descartadas nas
primeiras rodadas `regional_rows_001`–`003` permanecem para auditoria; usar `_004`.

As especializações não são ativadas em outros volumes apenas por semelhança.
A continuação deve tratar parágrafos quebrados, recuperar material omitido via
OCR alternativo em staging e extrair a hierarquia CAPUT/TITULUS. Só depois
avaliar localização dos destinos sobre entradas de qualidade suficiente.

Validação local: 111 testes passaram, incluindo conservação, proprietários de
cláusula, números deslocados, namespaces, limites mistos, cabeçalhos alternados,
regressões anteriores, SQLite readonly nas entradas e WAL na saída.
