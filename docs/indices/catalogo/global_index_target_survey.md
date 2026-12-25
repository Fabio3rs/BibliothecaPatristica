# Varredura global de destinos experimentais

Reexecução global e panorama atualizado em
[global_index_progress_20261106.md](../../historico/2026/catalogo/global_index_progress_20261106.md):407 partes,
20 processos, comparação por ocorrência e reconstrução dos mapas especializados.
Os números abaixo permanecem o registro histórico da primeira rodada.

Execução: `data/index_entry_parser/global_targets_001/`. Implementação:
`tools/indexing/global_target_survey.py`; CLI: `scripts/survey_global_index_targets.py`.
Rodada de 2026-11-05, com 20 processos reais (multiprocessing spawn).
407 tarefas concluídas, sem falhas de execução nem erros dos cinco perfis.
Fontes e bancos anteriores somente leitura; zero inferências e zero aplicação.

## População e seleção

- 288.278 arquivos físicos examinados; 794.678 marcadores de cabeçalhos/rodapés.
- 3.470 páginas de extração selecionadas, de 321 volumes/partes.
- 273.360 unidades experimentais e 273.103 grupos literais.
- 227 volumes com grupos de referências; 86 sem extração selecionada.
- 18 fontes ausentes/alteradas e quatro erros históricos do parser preservados
  em `source_pending.json`. Há 1.811 grupos bloqueados por fonte/span inválido.
- 1.016 arquivos sem wrappers reconhecidos pelo leitor de cabeçalhos; isso não
  significa ausência de conteúdo. Os inventários registram os arquivos lidos.

A campanha de descoberta é a base; o snapshot cadastrado especializado substitui
páginas coincidentes; o consolidado de 480 fontes tem precedência sobre ambos;
as 28 fontes de cláusulas PG104 usam a recuperação mais recente.
Não somar estas unidades às campanhas anteriores. As 273.360 unidades são candidatos
de vários materiais editoriais, não verbetes alfabéticos certificados nem cobertura
integral dos índices impressos. Os IDs de runs e caminhos estão em config.json.

| Coleção | Volumes/partes | OCRs examinados | Grupos literais |
|---|---:|---:|---:|
| PG | 164 | 119.517 | 111.971 |
| PL | 223 | 152.665 | 159.210 |
| PO | 20 | 16.096 | 1.922 |

## Ligações com convenção documentada

| Índice de origem | Ocorrências com arquivos candidatos |
|---|---:|
| PG104 | 2.529 |
| PO022 | 486 |
| PG069 | 311 |
| PL010 | 138 |
| PG110 | 114 |
| **Total** | **3.578** |

São 5.392 ocorrências interpretadas ou dependências representadas nesses perfis.
Das 3.578 com arquivos, 1.640 têm um arquivo e 1.938 têm de dois a quatro.
O total inclui 637 ligações apenas ao arquivo do marcador, sem extensão delimitada.
PG104 reproduz as 2.529 do piloto. A política de prioridade ao arquivo também
acrescenta 31 em PG069, 13 em PL010 e 13 em PG110 sobre as janelas desses perfis.

Ainda não há certificação semântica/atribuição do lema. Os perfis têm escopos
limitados; não descrevem todo o volume de origem ou toda sua numeração.
Leo permanece separado: 140 ocorrências sem mapa, sem fallback para Petropolitana.
Duas referências físicas reivindicadas por continuidades ficam explicitamente
pendentes; as montagens lógicas não são localizadas nesta campanha, evitando dupla contagem.

## Peneira numérica global, sem namespace confirmado

190.818 grupos com listas numéricas simples produziram 234.226 tokens numéricos.
A coincidência com cabeçalhos apoiados por sequência encontrou candidatos para
150.777 tokens; 83.449 ficaram sem coincidência elegível.

| Arquivos por token com coincidência | Tokens |
|---|---:|
| 1 | 136.314 |
| 2–4 | 12.533 |
| 5–20 | 1.473 |
| Mais de 20 | 457 |

**Esses 150.777 não são referências resolvidas.** O número ainda pode designar
linha, capítulo, página de outra edição ou outro volume. Sem convenção documentada,
o registro conserva `number_role=uninterpreted_numeric_token`,
`namespace_status=unmapped` e `tier=unmapped_namespace_screen`.
Nem coincidência única comprova a identidade da numeração.

Não se interpreta sufixo físico como paginação. Não se interpolam números ausentes,
não se transportam números entre volumes sem perfil, não se usam números do corpo
como cabeçalhos e não se expandem intervalos/ibid/tomos pela gramática genérica.
Os arquivos de origem da seleção são excluídos da peneira para evitar encontrar
a própria citação no índice; isso pode excluir páginas mistas legítimas e é uma
limitação explícita. Todos os resultados têm `verified=false`.

## Bloqueios e próximos alvos

- 72.199 grupos exigem revisão de segmentação/notação antes da peneira.
- 2.560 têm notação não suportada; 1.328 não foram interpretados dentro de perfis.
- 1.811 têm fonte/span inválido; dois aguardam tratamento das continuidades.
- As coincidências investigativas mais numerosas incluem PL058, PL221, PG033,
  PG113, PG148, PG109 e PG131. Priorizar documentação da numeração por seção,
  especialmente PG113/PG148; não promover esses resultados pelo volume de acertos.
- Manter recuperação de OCR separada. Uma fonte alterada exige realinhamento,
  não nova tentativa contra spans antigos.

## Integridade e reprodução

`survey.sqlite` separado, WAL, quick_check ok e nenhuma falha de FK.
Os dois bancos de entrada mantiveram tamanho/mtime; são abertos mode=ro/query_only.
51 testes focados passaram. Nenhuma medição de precisão ou recall foi realizada.

`by_volume.csv`: todos os 407 volumes, inclusive os sem extração.
`diagnostics.json`: totais por coleção e denominadores por volume.
`volumes/<volume>/`: inventários com hashes, marcadores/spans, grupos, ocorrências,
seleção de fontes, perfis e resumo. `config.json`: inputs, runs, política e hash do código.
`execution.log`: log dos 407 trabalhos. O inventário registra o hash lido de cada
arquivo; os mapas documentados e fontes de referências são revalidados ao fim do
worker. A varredura global de cabeçalhos não é um snapshot atômico do filesystem.

```bash
python scripts/survey_global_index_targets.py \
  --workers 20 \
  --out data/index_entry_parser/global_targets_proxima
```

Usar diretório novo. Para um subconjunto, repetir `--volume PG104 --volume PG069`.
Os argumentos `--parser-run` são ordenados por precedência; `--profile` substitui
a lista padrão. Não há atualização do banco real. A execução lê cabeçalhos de todo
o corpus e consome apenas extrações existentes, sem reextrair verbetes.

```bash
.venv/bin/python -m pytest -q \
  tests/test_global_target_survey.py tests/test_literal_target_links.py \
  tests/test_parser_target_experiment.py tests/test_parser_target_notation.py \
  tests/test_audit_alphabetical_numbering.py
```
# Investigação posterior dos candidatos

A auditoria das coincidências únicas e múltiplas, com instruções editoriais
documentadas e conferências dirigidas de fac-símiles, está em
[header_target_audit.md](../../historico/2026/recuperacao/header_target_audit.md). Seus resultados ficam em
staging separado e não alteram os totais históricos deste levantamento.
