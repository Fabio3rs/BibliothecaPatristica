# Localização experimental de destinos a partir do parser literal

Atualização de cobertura: [descoberta mecânica em todos os volumes](../catalogo/index_coverage_experiment.md)
documenta o levantamento das páginas finais, a fila baseada nas regras do
localizador existente e a extração experimental de fontes ainda não cadastradas.

Em 2026-11-05 foi implementada uma ponte entre os candidatos de
`data/index_entry_parser/experiments.sqlite` e o auditor existente de numeração
interna. Objetivo: reduzir a lista de arquivos físicos a conferir por ocorrência
impressa, sem importar verbetes nem declarar destinos resolvidos.

Código: `scripts/locate_parser_experiment_targets.py` e
`tools/indexing/parser_target_experiment.py`. Reutiliza `build_series` e
`supported_sequence_nodes` de `scripts/audit_alphabetical_numbering.py`, a abertura
readonly do experimento e o inventário físico de `tools/corpus_utils.py`.

A versão v3 acrescenta identificação bibliográfica documentada entre volumes e
extração estruturada inicial das folhas de rosto. Ver
[folhas de rosto e xrefs](../recuperacao/title_page_xrefs_experiment.md) para fontes, campos,
comandos e resultados PL010→PL009. O número de tomo da obra é independente do
volume da coleção; a folha de rosto não substitui a declaração de paginação do
índice. As execuções v1/v2 abaixo permanecem como histórico.

## Escopo e regras

O perfil explícito declara volume, intervalo físico do índice, perfil de parser,
notação e região do corpo a pesquisar, além de uma declaração editorial literal
com hash de origem. A versão inicial aceitava listas simples de páginas e
numeração interna no corpo (`plain_page_list`, `body_sequence`). A versão v2
acrescenta perfis conservadores para tomo/página, página/linha e página com
subscrito/nota, descritos abaixo. Remissões e notações não suportadas permanecem
fora do teste; flags somente são admitidas por listas explícitas por perfil.
A declaração da gramática é uma decisão do perfil, nunca inferida de uma vírgula.

O piloto PG069 inclui fontes de índice 740–743, sem a transição editorial em 744,
e pesquisa blocos latinos dos arquivos físicos 80–210. A edição histórica dos
números grandes não é identificada; o namespace recebe nome local investigativo.
Não se transporta a numeração Migne dos cabeçalhos para essas referências.

Cada ocorrência é preservada em ordem, inclusive repetições. Para cada número n,
o código exige marcadores candidatos únicos e suportados por sequência para n e
n+1; ambos devem estar em ordem, com todos os arquivos físicos intermediários
presentes e distância máxima configurada. A janela inclui os arquivos das duas
fronteiras, sem afirmar que todo o texto pertence à referência. Não há
interpolação de marcadores ausentes nem truncamento de janelas longas. Os offsets
herdados do auditor são relativos ao corpo limpo do idioma selecionado, não ao XML
bruto; snippets, caminhos e hashes permitem reexaminar o OCR original.

Mesmo um resultado `bounded_window_candidate` mantém `verified=false`. Séries de
notas ou citações também podem crescer monotonicamente. A evidência numérica
precisa de contexto editorial e de revisão do conteúdo.

## Ensaios executados e falso candidato identificado

Fonte congelada do parser: run `c111c87b1a2646509eaffc44d0192e60`, do levantamento
com 20 workers. Os quatro erros históricos de arquivo ausente continuam nesse
snapshot; a correção posterior do banco real não reescreve os resultados antigos.

1. `data/index_entry_parser/targets_pg069_001`: 20 verbetes, 29 ocorrências,
   perfil sem âncoras. Recuperou as janelas de Rachel, mas produziu um falso
   candidato para `Incarnatio ... 78, 79` no arquivo físico 200. Os snippets
   mostram números de chamadas após citações bíblicas, inseridos numa série
   70–87, e não evidência da paginação citada pelo índice. Esse resultado foi
   preservado como diagnóstico de falha, não aplicado.
2. `targets_pg069_002`: mesmos 20 verbetes, agora com os marcadores 138 no físico
   128 e 160 no físico 144, conferidos anteriormente pelo assistente nos
   fac-símiles e documentados em `pg069_facsimile_provenance_review.md`. O auditor
   verifica os hashes atuais dessas fontes e elimina posições incompatíveis com
   a ordem dessas âncoras. Foram rejeitados 328 nós; as falsas associações 78/79
   ao físico 200 passaram a `missing_supported_boundary`. A janela pesquisada
   continua limitada, portanto isso não estabelece os destinos corretos de 78/79.
3. `targets_pg069_all_scoped_001`: processados todos os 571 verbetes elegíveis
   dentro desse perfil, usando o mesmo mapa de 131 arquivos.

| Medida da terceira execução | Resultado |
|---|---:|
| Verbetes elegíveis processados | 571 |
| Ocorrências de referência | 644 |
| Ocorrências com janela candidata delimitada | 280 |
| Ocorrências sem fronteira suportada | 363 |
| Ocorrências com marcadores ambíguos | 1 |
| Verbetes com todas as ocorrências delimitadas | 243 |
| Máximo de arquivos distintos por verbete | 7 |

Outros 104 candidatos das páginas de índice selecionadas exigem revisão de
segmentação/notação. 41.637 candidatos do levantamento completo estão fora do
perfil; isso não é uma taxa de falha de localização. Os casos sem fronteira
incluem referências fora da região investigada. O parser/contexto ainda pode
estar errado mesmo quando uma janela foi encontrada.

Para `Rachel formosa ... collectæ`, as janelas 123→116–117, 124→117,
130→121–122 e 184→163–164 coincidem com a auditoria visual anterior. Pax160→144–145
foi também reproduzido. São casos de desenvolvimento, alguns usados para escolher
escopo/âncoras: **não constituem benchmark independente ou medição de precisão**.
`development_comparison.json` registra a comparação de Rachel e o hash da
avaliação anterior. Rebecca91/92/96 permanece sem conferência visual nesta rodada;
a janela calculada não a transforma em referência verificada.

## Execução

```bash
python scripts/locate_parser_experiment_targets.py \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --parser-run c111c87b1a2646509eaffc44d0192e60 \
  --profile data/index_entry_parser/profiles/pg069_internal_anchored_pilot.json \
  --include-term Rachel --include-term Pacis --include-term Rebecca \
  --limit 20 --seed 42 \
  --out data/index_entry_parser/targets_pg069_next
```

Para os 571 elegíveis, omitir `--include-term` e usar `--limit 10000`. O limite é
por verbete, nunca por referência dentro do verbete. `--max-file-gap` padrão 3.
Diretório de saída deve ser novo. Seleção reproduzível: correspondências dos
termos solicitados primeiro, restante sorteado com seed. Sem termos, amostragem
uniforme dos elegíveis. Não há CLI `--all-volumes` nesta etapa: cada convenção
precisa de perfil e evidência próprios antes de expandir.

Artefatos: `config.json`, `sources.json`, `results.json`, `summary.json`,
`report.md`. No SQLite experimental são acrescentadas somente as tabelas
`parser_locator_runs` e `parser_locator_results`, em WAL, vinculando run do parser,
fingerprint e ID do candidato. O banco deve possuir o identificador do experimento;
um SQLite arbitrário é rejeitado. As tabelas do parser não são modificadas.
O programa não abre o banco principal nem `ocr_versions.db`, não chama APIs,
embeddings, Jev ou Codex, e não tem opção de aplicação em produção.

## Testes e próximos passos

111 testes passaram: parser genérico, perfis PO, auditor de numeração e oito
novas regressões da ponte (repetições, notação composta, arquivos intermediários,
fronteiras ambíguas/invertidas, fontes alteradas, duplicação física e persistência
isolada). Nenhuma chamada de inferência na suíte.

Para continuar a expansão: separar regiões e namespaces por seção; ampliar as janelas
com verificação de continuidade/reinícios; revisar exemplos fora dos casos de
desenvolvimento; usar os arquivos candidatos como entrada de avaliação temática.
Para PL010 é necessário preservar tomo/Verona; PG110 exige página/linha e série
Leo; PO exige distinguir página, subscrito, nota e loci bíblicos. Não aplicar a
gramática PG069 a esses volumes. O helper de cabeçalhos existente continua útil
para seções que comprovadamente citem essa numeração, mas não foi executado como
fallback no piloto PG069.

## Expansão PL010, PG110 e PO022 — 2026-11-05

Implementação `parser-target-window-v2`, com interpretação literal separada em
`tools/indexing/parser_target_notation.py`. Reutiliza o mesmo levantamento do
parser, os mesmos helpers de sequência e o mesmo SQLite experimental. Cada
execução guarda seu perfil e hashes; resultados anteriores não são sobrescritos.

| Índice | Fontes físicas do índice neste recorte | Interpretação aceita | Destinos pesquisados |
|---|---|---|---|
| PL010 | 481–489 | Uma referência explícita `I, página` ou `II, página` por entrada | I: PL009/1–500; II: PL010/1–461 |
| PG110 | 661–665 | Um par página/linha, opcionalmente seguido de um par `Leo` | Petropolitana: PG110/26–647; Leo sem mapa |
| PO022 | 313–318 | Partes do parser PO: página, página/subscrito, página/nota | Cabeçalhos entre colchetes de PO022/213–312, obra de Severo |

Não há herança automática de tomo, nem interpretação de `770, 9` como duas
páginas em PG110. Linhas, subscritos, notas, qualificadores e ocorrências repetidas
permanecem separados e literais. A localização é da página; a linha/subdivisão
interna não foi localizada. Formas compostas não reconhecidas ficam para revisão.
As fontes e os spans do parser são revalidados antes da execução.

PO022 possui reinícios da paginação entre obras: uma busca global de `[45]`
poderia pegar outra obra. O perfil delimita Severo e só usa números literalmente
observados em cabeçalhos com suporte de sequência. Não interpola lacunas pelo
deslocamento entre sufixos e páginas. Uma página física única recebe
`header_page_candidate`; múltiplas recebem `ambiguous_header_pages`. Ambos
continuam com `verified=false`. O perfil PO022 **não se aplica automaticamente
aos demais volumes PO**.

### Resultados de todos os elegíveis dos recortes

| Índice | Verbetes elegíveis | Ocorrências | Ocorrências com arquivos candidatos | Verbetes com todas as ocorrências delimitadas |
|---|---:|---:|---:|---:|
| PL010 | 172 | 172 | 103 | 103 |
| PG110 | 197 | 337 | 101 | 36 |
| PO022 | 194 | 512 | 486 | 171 |
| Total | 563 | 1.021 | 690 | 310 |

São contagens de localização candidata, **não acurácia**. Outros 869 candidatos
de PL010, 270 de PG110 e 104 de PO022 no recorte exigem revisão de notação ou
segmentação. Os arquivos/resultados estão em:

- `data/index_entry_parser/targets_pl010_all_scoped_001/`, run `8a74cf7f484743da9bcb15bc0172e24f`.
- `data/index_entry_parser/targets_pg110_all_scoped_001/`, run `6aff52e20b5e48ecb8bfc5079f7fe627`.
- `data/index_entry_parser/targets_po022_all_scoped_001/`, run `95356ff31e1c4c448f8b3a59f430c9e6`.

PL010: 36 ocorrências sem fronteiras, 32 ambíguas e uma com marcadores em ordem
invertida. PG110: 94 sem fronteiras, duas ambíguas e **140 referências Leo sem
mapa**; não se reutiliza o mapa Petropolitana para elas. PO022: 26 ocorrências sem
cabeçalho suportado. Cada referência localizada em PL/PG retorna até dois arquivos
nessas execuções; um verbete PO pode citar muitas páginas, chegando a 46 arquivos
distintos. Isso não representa uma janela contínua de 46 arquivos.

### Conferência visual e uma falha de OCR explicada

Antes das execuções completas, foram sorteados 30 verbetes elegíveis por perfil,
seed 42 (`targets_pl010_001`, `targets_pg110_001`, `targets_po022_001`). A inspeção
de exemplos identificou:

- **PL010 → PL009:** `Fides animæ et cordis officium est, I, 205.` foi associado
  erroneamente ao físico 66: ali `205.` é um parágrafo do prefácio. O destino
  visual está no **físico 233**, com marcador grande `205` e a frase do índice.
  O XML desse arquivo omitiu `204/205` do corpo e admite em `<notas>` que os
  considerou paratexto da digitalização. Logo, esse caso não é uma falha da busca
  temática: o marcador impresso necessário ao mapa foi removido no OCR.
- Para reduzir falsos contadores, o perfil posterior usa âncoras visuais
  I/105→PL009/184, I/225→PL009/243 e II/409→PL010/221. Também inclui blocos
  `misto`, pois o marcador 225 está em um deles. O ensaio `targets_pl010_002`
  repete a mesma seleção: o falso 205→66 passa a `missing_supported_boundary`,
  com nenhum destino mecânico inventado. São 23 referências delimitadas, quatro
  ambíguas e três sem fronteiras nessa amostra, contra 17/11/2 antes. As duas
  mudanças foram feitas juntas; não atribuir a melhora a apenas uma delas.
- **PG110/454:** marcador interno `617` junto de `δικαιοκρισία`, cabeçalhos Migne
  899–900 e marcador 618 abaixo. A imagem confirma a distinção entre numerações;
  não certifica a contagem da linha editorial.
- **PO022/318 → 255:** índice imprime `ἀνάθεμα cf. 45` com subscrito 13;
  o físico 255 mostra `[45]` no cabeçalho e a palavra na tradução francesa.
  Página global impressa 245 não é a paginação citada.

Auditoria com caminhos reais, hashes de OCR/imagens, observações visuais e
comparação do falso positivo: `data/index_entry_parser/target_expansion_review_20261105/evidence.json`.
Revisor: assistente, não revisão humana independente. Âncoras escolhidas durante
desenvolvimento não são conjunto de teste. Não houve alteração do OCR nem dos
bancos de produção, e a associação visual I/205→233 permanece só nesse artefato.

### Reproduzir ou ampliar

```bash
python scripts/locate_parser_experiment_targets.py \
  --parser-run c111c87b1a2646509eaffc44d0192e60 \
  --profile data/index_entry_parser/profiles/po022_bracketed_pilot.json \
  --limit 10000 --seed 42 \
  --out data/index_entry_parser/targets_po022_next
```

Outros perfis: `pg110_page_line_pilot.json` e
`pl010_verona_tomes_anchored_pilot.json`, no mesmo diretório. O perfil PL anterior,
sem âncoras, permanece preservado para reproduzir a falha. Usar saída nova e
`--limit 30` para outra amostra, ou mudar seed. Não são necessárias chaves/API.

Validação final: **121 testes passaram**, cobrindo parser, perfis PO, auditor,
ponte e dez testes adicionais parametrizados de notação/localização: separação
de página/linha/Leo, tomos sem herança, subscritos/notas/repetições, spans
inconsistentes, cabeçalhos restritos à obra, lacunas não interpoladas, duplicidade,
destinos entre volumes e namespace não mapeado. A suíte não chama inferência.

Próximos estudos: mapear Leo separadamente; recuperar marcadores omitidos com
evidência visual em camada própria; revisar amostras sem usar as âncoras de
desenvolvimento como teste; criar perfis para os demais volumes PO após confirmar
o significado da paginação de cada fascículo. PG148/PG113 continuam dependendo
de segmentação/convenções próprias, não da gramática simples destes três perfis.

## Ampliação mecânica e exportação para revisão — 2026-11-05

Implementação `parser-target-window-v4`, sem chamadas de inferência. O novo perfil
`data/index_entry_parser/profiles/pl010_verona_lists_anchored_pilot.json` amplia
a notação para `explicit_tome_list`. Motivo: uma lista como `I, 225, 226` era
inteiramente bloqueada apesar de explicitar o tomo aplicável às duas páginas.

O parser agora aceita listas numéricas ininterruptas com tomo inicial explícito,
incluindo mudança de tomo (`I, 224, II, 28`) e intervalos fechados (`I, 206–208`).
Cada ocorrência conserva literal e span; o intervalo continua sendo uma única
ocorrência. A herança guarda o span do último tomo explícito **na mesma lista**.
Não herda entre verbetes, não expande `ibid./seq.` e não reparte texto concatenado
em novos lemas. Flags de dependência continuam bloqueando a interpretação.
Para um intervalo N–M, a janela precisa dos marcadores N e M+1, sem ambiguidade,
com arquivos intermediários presentes e o mesmo limite físico das páginas simples.
O suporte a intervalos foi testado com fixtures; não apareceu nenhum intervalo
fechado elegível nesta amostra real de PL010.

### Resultados reais dentro dos perfis existentes

Parser de origem: `c111c87b1a2646509eaffc44d0192e60`; limite 10000; seed 42.
Resultados finais nos diretórios `data/index_entry_parser/mechanical_*_002`.
Comparação detalhada: `data/index_entry_parser/mechanical_progress_20261105.json`.

| Perfil / arquivos físicos do índice | Entradas interpretadas | Ocorrências | Com candidatos delimitados | Pendências de localização | Entradas ainda sem interpretação |
|---|---:|---:|---:|---:|---:|
| PL010 / 481–489 | 190 | 216 | 125 | 91 | 851 |
| PG069 / 740–743 | 571 | 644 | 280 | 364 | 104 |
| PG110 / 661–665 | 197 | 337 | 101 | 236 | 270 |
| PO022 / 313–318 | 194 | 512 | 486 | 26 | 104 |
| Total | 1152 | 1709 | 992 | 717 | 1329 |

PL010 anteriormente: 172 entradas, 172 ocorrências e 103 com candidatos.
Agora são **18 entradas e 22 ocorrências delimitadas adicionais**. Exemplos:
`GAIUS, II, 598, 695, 705, 707.` e `Idem Evangelii praedicator et legis lator,
I, 225, 226.`. As assinaturas de localização de todas as 1134 entradas anteriores
permaneceram iguais (número, série, status e arquivos candidatos).

Os 992 itens de revisão têm entre **1 e 4 arquivos por ocorrência**: 693 com um,
296 com dois, um com três e dois com quatro. Isso é uma redução mecânica do
espaço de busca, não uma medida de recall ou confirmação de destino. Entradas
com várias citações continuam podendo apontar a muitos arquivos distintos.
Os quatro `source_task_errors` relatados vêm do snapshot histórico completo do
parser; não são quatro erros novos por perfil. Nenhuma leitura desta etapa falhou.

### Artefatos e contrato da revisão posterior

Além dos resultados e do relatório já existentes, cada execução produz:

- `editorial_maps.json`: mapas `editorial-candidate-map-v1` com namespaces,
  vínculos entre obra/tomo/volume, escopos, fontes, hashes e marcadores apoiados
  por sequência ou âncora. `map_id` deriva do conteúdo; o corpo OCR completo não
  é duplicado no mapa. Os mapas não certificam a identidade editorial dos números.
- `semantic_candidates.jsonl`: fila `parser-semantic-candidate-v1`, uma linha por
  ocorrência delimitada, mantendo **todos** os arquivos candidatos. Inclui texto
  da consulta, entrada literal, origem e spans, referência interpretada, edição,
  tomo, volume de destino, hashes e `map_id`. Repetições impressas têm `job_id`
  diferente. `gold_label=null`, `verified=false`, `application_supported=false`.
- `mechanical_pending.jsonl`: ocorrências sem delimitação suficiente, incluindo
  números ausentes, ambiguidade, namespace não mapeado e fronteiras invertidas.
- `notation_pending.jsonl`: entradas do escopo cujo formato ou segmentação não
  foi interpretado, preservando literalmente origem, flags e hash. Abrange todo
  o escopo do perfil, mesmo quando `--limit` limita as entradas elegíveis sorteadas.

`tools/indexing/parser_target_exports.py` valida hashes e spans antes de exportar.
O consumidor futuro deve chamar `validate_job_sources` novamente antes de usar
uma tarefa, pois os arquivos podem mudar depois da geração.

**A fila ainda não é um adaptador para as CLIs Qwen/Jev.** A implementação desta
etapa não executa esses serviços. Fluxo proposto: reconstruir o contexto do lema,
usar os candidatos numéricos, opcionalmente ordenar com Qwen e depois conferir
semanticamente com Jev. Uma negativa semântica não prova que o mapa numérico ou
a transcrição esteja correto; pode indicar justamente falha neles.

`query_context_status=unverified` é deliberado. Por exemplo, `Est indemutabilis`
e `tam invisibilis` têm números interpretáveis, mas não identificam por si sós o
assunto herdado do lema. `context_candidate_id` e flags são preservados; não
inventamos um pai nem enviamos automaticamente consultas incompletas. Também
não usamos estes candidatos como rótulos ouro para avaliar embeddings.

### Reexecutar sem inferência

```bash
python scripts/locate_parser_experiment_targets.py \
  --parser-run c111c87b1a2646509eaffc44d0192e60 \
  --profile data/index_entry_parser/profiles/pl010_verona_lists_anchored_pilot.json \
  --limit 10000 --seed 42 \
  --out data/index_entry_parser/mechanical_pl010_lists_next
```

O script grava apenas no banco experimental e em um diretório de saída novo.
Não altera OCR, imagens, extrações anteriores nem o banco atual de índices.

Validação: **151 testes passaram**, incluindo gramáticas de tomos/listas,
intervalos, rejeição de herança entre entradas, preservação de repetições/spans,
mapas estáveis, segregação de ambiguidades, alteração posterior de hashes,
exportação de pendências e regressões dos parsers existentes. Suíte offline:

```bash
.venv/bin/python -m pytest -q \
  tests/test_title_page_experiment.py tests/test_parser_target_notation.py \
  tests/test_parser_target_experiment.py tests/test_audit_alphabetical_numbering.py \
  tests/test_entry_parser_bulk.py tests/test_entry_parser_formats_misc.py \
  tests/test_entry_parser_po.py tests/test_entry_parser_formats_editorial.py \
  tests/test_entry_parser_formats_greek.py tests/test_index_entry_parser_experiment.py
```

Ainda falta ampliar perfis e limites editoriais aos demais volumes, recuperar
lemas/contextos herdados, mapear Leo, e tratar marcadores ausentes do OCR mediante
evidência visual. Os quatro perfis acima não cobrem os 407 diretórios do corpus.
