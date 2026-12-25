# Panorama global dos destinos dos índices — 2026-11-06

Varredura concluída em todos os **407 volumes/partes**, com **20 processos**.
Foram lidos **288.278 arquivos OCR**, sem falhas de execução e sem erros dos
perfis documentados. Zero inferências; nenhuma alteração de OCR ou dos bancos
de origem. Os dois bancos de entrada mantiveram tamanho e mtime durante a execução.

## Escopo e artefatos

- Survey atual: `data/index_entry_parser/global_targets_20261106_002/`.
- Auditoria, mapas reconstruídos e suplemento:
  `data/index_entry_parser/global_progress_20261106_001/`.
- Panorama: `global_progress_20261106_001/overview/report.md`.
- Todos os volumes: `overview/by_volume.csv`.
- Comparação exata: `overview/comparison.json`.
- Fontes bloqueadas: `overview/source_pending.json`.
- Volumes sem seleção/grupos: `overview/coverage_gaps.json`.
- Proveniência: configurações e manifests de cada etapa; hashes dos inputs do
  relatório em `overview/manifest.json`. Logs preservados em `logs/` e no survey.

Esta execução renova a localização sobre a seleção experimental existente.
Não reextrai todos os índices, não mede recall do material impresso e não altera
resoluções anteriores. A seleção global usa as mesmas versões explícitas de
extração do levantamento anterior; as recuperações posteriores são examinadas
em camadas separadas. Falta de uma página na seleção não significa ausência de índice.

## População e localização

| Medida da seleção global | Total |
|---|---:|
| Fontes de extração selecionadas | 3.470 |
| Unidades experimentais | 273.360 |
| Grupos literais de referências | 273.103 |
| Volumes com grupos | 227 |
| Volumes sem extração selecionada | 86 |
| Fontes ausentes/alteradas | 18 |
| Erros históricos de parser | 4 |
| Grupos bloqueados por fonte/span | 1.811 |
| Grupos marcados para revisão de segmentação/notação | 72.199 |

As marcas de revisão não são contagens de erros confirmados: incluem perfis e
notações que o localizador genérico deliberadamente não interpreta.
Há ainda 94 volumes com alguma fonte selecionada, mas sem grupos de referências.

| Camada | Ocorrências |
|---|---:|
| Perfis documentados com arquivos candidatos | 3.578 |
| Tokens numéricos com coincidências em cabeçalhos/rodapés | 150.777 |
| Tokens numéricos sem coincidência elegível | 83.449 |

Dos 150.777 tokens com coincidências, 136.314 têm um candidato; 12.533 têm de dois
a quatro; 1.473 têm de cinco a vinte; 457 têm mais de vinte. **Unicidade numérica
não comprova a edição, a função do número ou a atribuição ao verbete.**

A auditoria reclassificou as 234.226 ocorrências da peneira numérica:

- 493 com candidatos sob namespace documentado;
- 199.860 com namespace ainda não verificado;
- 33.641 com contexto/numeração que exige revisão;
- quatro com namespace documentado, mas cabeçalho a revisar;
- 228 com namespace documentado, sem candidato.

Essas categorias repartem a peneira; não representam vínculos adicionais a somar
a ela. Nenhum destes totais representa referências certificadas semanticamente.

## Avanços especializados reexecutados

| Escopo | Ocorrências examinadas | Com janela/conjunto candidato |
|---|---:|---:|
| PG033, paginação beneditina delimitada | 670 | 279 |
| PG109, números internos 369–472 | 523 | 454 |
| PL058, Gennadius | 1.946 | 769 |
| PL058, Victor | 5.540 | 872 |
| PL031, Orosius 207–210 | 2.532 | 17 |
| PO015, índice bíblico | 314 | 245 |
| PO016, índice bíblico | 193 | 186 |
| PO022, índice bíblico | 149 | 138 |

As populações se sobrepõem ao survey. Não somar a coluna de candidatos à
localização global. Em Gennadius, somente 107 ocorrências usam janelas com ambos
os limites conferidos visualmente. Em Victor, 860 das 872 ainda estão na faixa
duplicada 55–64. PO016 mantém namespace contextual sujeito a revisão. O piloto
de Orosius é muito pequeno: 2.515 ocorrências estão fora da faixa207–210.
PG148/142 também foi reconstruído como regressão dirigida, sem extrapolação ao volume.

O suplemento de PL058/566 e611 foi reconciliado novamente contra a seleção atual:
77 unidades, 80 grupos, 123 números elegíveis. Cinco números recebem janelas com
limites conferidos; 18 recebem alternativas duplicadas; 13 são apenas diagnósticos
por sequência; 76 estão fora dos mapas; 11 têm limites insuficientes. Há dois grupos
bloqueados pelo conflito OCR/impresso e cinco por notação/herança ainda não tratada.
Esse suplemento permanece separado dos totais globais e não substitui a seleção inteira.

## Comparação e integridade

Contra `global_targets_001`, a comparação por ID encontrou **zero grupos e
ocorrências adicionados, removidos ou com estado/evidência alterados**. A comparação
das arestas ocorrência→arquivo também encontrou zero acréscimos e remoções.
Portanto, repetir a análise não produziu ganho novo na mesma população.

Victor também conservou as mesmas 5.540 ocorrências e todos os conjuntos candidatos
da campanha `section_ends_v3_final`. Os demais pilotos reproduziram os resultados
recentes. As melhorias locais continuam úteis, mas ainda não foram unificadas
numa seleção global que substitua os resultados anteriores por ocorrência.

65 testes passaram: 63 dos localizadores, survey, auditoria e conciliação; dois
do novo comparador. O survey e os cinco SQLite produzidos na campanha passaram
por `quick_check` e conferência de chaves estrangeiras, sem erros.

## Próximas prioridades

1. Unificar os mapas especializados numa camada por ocorrência, com substituição
   explícita do namespace genérico e preservação das alternativas/ambiguidades.
2. Ampliar mapas com grande população fora do piloto: Victor e Orosius; estudar
   separadamente as convenções dos próximos volumes. Não ampliar faixas cegamente.
3. Resolver contextos de numeração interna e tomo, que explicam a maior parte das
   33.641 ocorrências sinalizadas pela auditoria.
4. Cobrir os 86 volumes sem seleção, distinguindo falta de execução de ausência
   editorial. Nos 94 sem grupos, revisar família e escopo antes de concluir que
   não há referências materiais.
5. Reextrair as 18 fontes alteradas/ausentes e os quatro erros históricos quando
   suas fontes estiverem estabilizadas. A localização não reutiliza spans obsoletos.

Maiores populações de grupos selecionados: PL0587.328, PL2216.397, PL0106.244,
PG0845.292, PL0794.414, PL0634.356 e PG0334.272. A concentração é experimental,
inclui materiais de várias famílias e não constitui contagem de verbetes certificados.

## Reprodução

Use saídas novas. A varredura geral e a auditoria são executadas sequencialmente:

```bash
python scripts/survey_global_index_targets.py \
  --workers 20 --out data/index_entry_parser/global_targets_proxima

python scripts/audit_header_target_candidates.py \
  --survey data/index_entry_parser/global_targets_proxima \
  --out data/index_entry_parser/global_progress_proxima/header_audit
```

Reconstrua os pilotos pelos comandos da
[campanha de mapas](../../../indices/recuperacao/section_numbering_map_campaign.md), apontando os experimentos
PL para `global_targets_proxima/volumes/<volume>` e os internos PG para o novo
`header_audit/audit.sqlite`. As saídas da campanha usadas pelo relatório se chamam
`pg033`, `pg109`, `pg148`, `gennadius`, `orosius`, `victor`, `po` e `supplement`.
O suplemento usa o novo `config.json` do survey e rotas para os mapas reconstruídos.
Os perfis e rotas efetivamente usados nesta rodada estão registrados nas respectivas
configurações e em `global_progress_20261106_001/supplement_routes.json`.

O novo relatório é reproduzível sem inferência:

```bash
python scripts/report_global_index_progress.py \
  --before data/index_entry_parser/global_targets_001 \
  --survey data/index_entry_parser/global_targets_20261106_002 \
  --audit data/index_entry_parser/global_progress_20261106_001/header_audit \
  --campaign data/index_entry_parser/global_progress_20261106_001 \
  --out data/index_entry_parser/global_progress_relatado_novamente
```

O comparador abre os SQLite existentes em `mode=ro`/`query_only`, compara
identidades e destinos, gera JSON/CSV/Markdown e mantém os pilotos como camadas
não aditivas. Não apresenta a ausência de mudança como melhora de qualidade.
