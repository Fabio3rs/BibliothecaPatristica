# Cobertura dos outros volumes e pontos de exclusão

Auditoria de 2026-11-07, após a incorporação das sete famílias de PG114/PO.
Implementação: `scripts/audit_index_catalog_coverage.py` e
`tools/indexing/catalog_coverage_audit.py`. Saída:
`data/index_catalog/all_volume_coverage_20261107_001/`.
Todos os bancos de origem e OCRs foram abertos somente para leitura. Não houve
inferência, incorporação de propostas ou alteração de localizadores.

## O que mudou na avaliação

A existência de registros em um volume não garante que suas outras seções foram
extraídas. O catálogo tinha 273 volumes representados e 351.205/386.436 registros
com destinos candidatos (90,88%). Esse percentual continua correto **para os
registros já selecionados**; não mede cobertura dos índices impressos do corpus.

| Etapa da auditoria atual | Quantidade |
| --- | ---: |
| Volumes/partes examinados | 407 |
| Arquivos OCR lidos | 288.278 |
| Erros de leitura | 0 |
| Arquivos com ocorrências no catálogo atual | 2.699 |
| Páginas com títulos candidatos de índice | 7.111 |
| Dessas páginas, sem ocorrências no catálogo | 4.683 |
| Dessas lacunas, em volumes já representados | 4.676 |
| Volumes com ao menos uma dessas lacunas | 174 (169 já representados) |
| Páginas selecionadas para contabilização de spans | 9.116 |

Uma página sinalizada pode conter cabeçalho repetido, página mista ou título
classificado incorretamente. Portanto, 4.683 é uma fila de investigação/execução,
não uma medição certificada de páginas omitidas. A checagem de caminhos encontrou
zero fontes do catálogo ausentes no inventário físico atual.

Das 4.683 páginas, 247 têm tentativa registrada mas nenhum registro no catálogo.
Para 4.436 não foi encontrada tentativa nas fontes consultadas: `run_pages` de
`data/index_entry_parser/experiments.sqlite`, manifestos `sources.jsonl` da
campanha global e três manifestos de extrações regionais. Outras campanhas não
fornecidas podem conter tentativas; não se afirma inexistência absoluta.

## Onde os scripts deixam material de fora

1. **Exclusão por volume inteiro.** `unrepresented_region_recovery.collect_sections`
   consulta `SELECT DISTINCT volume FROM items` e, por padrão, pula todas as
   regiões dos volumes presentes. Era uma campanha para volumes ausentes, mas
   não serve como estratégia geral de completude. A opção explícita de replay
   permite contornar essa seleção; a correção futura deve selecionar ocorrências
   e regiões faltantes, evitando duplicar as já incorporadas.
2. **Auditoria restrita aos ausentes.** `audit_index_missing_volumes.audit` também
   calculava a população por diferença entre volumes do corpus e do catálogo.
   O novo auditor inclui os 407, mesmo que tenham apenas uma página extraída.
3. **Seleção histórica limitada.** `global_target_survey.load_pages` reutiliza
   páginas de dois runs e da consolidação. Um desses runs foi alimentado por
   `coverage_all_tail24_001/discovery_candidates.jsonl`; ler cabeçalhos de todos
   os arquivos para localizar destinos não significa extrair todos esses arquivos.
4. **Cabeçalhos não abrem necessariamente regiões.** O detector separa
   `running_header` de `section_start`, para evitar propagações indevidas. Isso é
   útil, mas a extração não pode depender exclusivamente das aberturas detectadas.
   O auditor guarda ambos e os vizinhos imediatos, sem declarar limites finais.
5. **Gramáticas e tipos de bloco.** O parser genérico antigo exige padrões
   restritos de terminadores e ignora blocos que não sejam `texto_principal`.
   Notas/cabeçalhos com conteúdo de índice podem ficar fora. O novo auditor
   contabiliza separadamente corpo e outros blocos, preservando os resíduos.
6. **Títulos fora do vocabulário.** Uma procura independente e mais ampla deixou
   510 páginas com pistas não selecionadas pelo classificador principal. Exemplos:
   `GLOSSARIUM GRÆCUM` em PG007.02, `ONOMASTICON` em PG026 e `LEXICON ATHANASII`
   em PG028. Alguns são obras lexicográficas, outros índices ou catálogos; exigem
   classificação própria, não promoção indiscriminada a índice onomástico.

## Formatos confirmados em casos concretos

| Fonte física | Formato observado | Problema encontrado |
| --- | --- | --- |
| PG091/823 | Lemas gregos; `119 b`, `136 b`, listas e continuações | Run antigo: zero entradas, seis resíduos `unclosed_or_unsupported_text`. O `REF_END` antigo não aceita as letras a/b. |
| PL005/660 | Expressões latinas e pares como `V, 30`, `II, 67` | Sem tentativa em `run_pages`. O parser diagnóstico gera spans literais, mas deixa `V` no proprietário: precisa de gramática de pares e contexto. |
| PG122/768 | Várias cláusulas por verbete; `I, 217`, `I, 218`, `ibid.` | Sem tentativa em `run_pages`; a gramática simples não separa adequadamente namespace e herança. |

Foram examinados diretamente os três fac-símiles completos. Confirmam índices
reais e as notações acima; não se realizou transcrição independente integral nem
medição de precisão. Fontes, imagens, spans, trechos e resultados históricos:
`docs/fixtures/index_rebuild/catalog_coverage_cases.json`.

Assinaturas mecânicas nas páginas sinalizadas sem registros, não exclusivas:

| Assinatura | Páginas |
| --- | ---: |
| Romano seguido de arábico | 3.274 |
| `ibid.`/`ib.` | 2.455 |
| Arábico seguido de a–d minúsculo | 92 |
| Subscritos Unicode | 26 |
| Arábico, arábico (lista ou página/linha) | 3.836 |

O significado de romano/arábico deve vir da abertura: pode ser tomo, livro,
capítulo ou outra divisão. A assinatura não resolve esse namespace sozinha.

## Prioridade de recuperação

| Volume | Páginas sinalizadas sem registros |
| --- | ---: |
| PL219 | 644 |
| PL220 | 603 |
| PL221 | 581 |
| PL218 | 550 |
| PG084 | 193 |
| PL046 | 192 |
| PG064 | 85 |
| PL076 | 84 |

PL218–PL221 concentram 2.378/4.683 páginas (50,8%). Os cabeçalhos e textos lidos
nesses volumes incluem índices gerais/especiais da Patrologia, de editores e de
linguística, frequentemente com tomo/coluna e herança. Não são simples páginas
numéricas isoladas. A prioridade é cobrir seções completas com essas convenções,
começando por uma seção delimitada e verificável, e reaplicar o mesmo mecanismo
às demais. PG091 oferece um controle menor para a família de número + letra.

Os parsers regionais atuais foram sondados em até seis páginas com título por
volume, priorizando páginas sem registros e com mais texto residual. Houve 1.391
sondagens ao todo. Nas 680 páginas sondadas sem registros, 617 produziram 73.839
propostas com spans literais válidos. **Não são 73.839 verbetes recuperados**:
o exemplo PL005 demonstra que um span válido ainda pode ter proprietário errado.
As propostas não foram incorporadas; exemplos e motivos residuais ficam no banco.

## Como interpretar a contabilização

As 9.116 páginas são a união de fontes do catálogo, páginas de regiões históricas
e páginas com títulos candidatos ±1 vizinho. Os envelopes históricos selecionam
arquivos, mas seus offsets não são aplicados cegamente ao OCR atual.

Cada corpo de bloco é dividido por união de spans registrados e seu complemento,
sem duplicar caracteres nas sobreposições. Referências numéricas dentro/fora dos
spans literais são contadas à parte. Mudança de hash não impede descoberta ou
sondagem; um span antigo sem comprovação literal é marcado como não revalidado.

Muitos registros antigos preservam somente `source_span`/`group_source_span` da
referência, não o texto integral do verbete. Por isso os 3.121.376 caracteres de
corpo dentro dos spans e os 51.633.916 fora deles **não são uma taxa de extração**.
Além disso, as páginas completas incluem texto não pertencente ao índice. Os
1.152.963 números de corpo fora de spans de referência também não equivalem a
referências omitidas: incluem datas, numeração textual e páginas fora de regiões.
O relatório conserva esses números como diagnóstico, sem convertê-los em recall.

## Reprodução

```bash
python scripts/audit_index_catalog_coverage.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --regions data/index_entry_parser/editorial_regions_all_v2_002/sections.jsonl \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --execution data/index_catalog/unrepresented_regions_20261106_002/execution.jsonl \
  --execution data/index_catalog/header_openings_20261107_002/extraction/execution.jsonl \
  --execution data/index_catalog/reviewed_missing_indices_20261107_005/extraction/execution.jsonl \
  --parser-db data/index_entry_parser/experiments.sqlite \
  --workers 20 --probe-pages-per-volume 6 \
  --out data/index_catalog/all_volume_coverage_rebuild
```

`--regions`, `--survey`, `--execution` e `--parser-db` são opcionais. Sem eles,
o auditor ainda relê todo o corpus e compara com o catálogo, mas tem menos pistas
regionais e históricas. `--volume` é repetível para desenvolvimento; não usar uma
varredura integral como teste unitário. A opção `--report-only` relê o banco da
auditoria e reconstrói a fila, sem repetir a descoberta integral do corpus.

Saídas: SQLite WAL `audit.sqlite` (uma linha por arquivo), `summary.json`,
`volumes.csv`, `volumes.json`, `priority_pages.json`, `independent_title_leads.json`,
`gaps.jsonl`, `gap_summary.json`, `gap_report.md`. Guardam seleção, fontes, hashes,
spans, estado de execução, propostas diagnósticas e contagem por volume.

O catálogo permanece com 386.436 registros e 351.205 com candidatos. Esta entrega
mede lacunas e fornece uma fila reexecutável; não mistura sondagem com recuperação
efetivamente incorporada.

Validação: 84 testes focados passaram. A repetição de PG091, PL005 e PG122 com
um worker reproduziu exatamente os registros de auditoria de 2.326 arquivos
da execução com 20 workers. `validation.json` registra o replay e a conferência
das contagens inalteradas do catálogo. Os casos visuais foram selecionados para
contrastar causas, não sorteados para medir precisão.
