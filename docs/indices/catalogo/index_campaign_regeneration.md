# Regeneração das campanhas de índices

Auditoria realizada em 2026-11-07 sobre as 13 camadas que alimentam
`data/index_catalog/consolidated_search_20261106_001/search.sqlite`.
O catálogo ativo não foi alterado.

**A regeneração integral dos 378.043 registros ainda não está demonstrada.**
Há reprodução comprovada de uma seleção histórica de páginas e de quatro
extrações especializadas. Consolidar bancos existentes não equivale a reconstruir
esses bancos a partir do OCR.

## Próxima etapa concluída: seleção bruta → survey → catálogo (2026-11-07)

`scripts/rebuild_index_search_from_raw.py` conecta a seleção reproduzível ao
localizador global, constrói a busca numérica e reaplica a herança de `ibid.`.
Esta rota **não abre nenhum banco antigo como insumo**: nem experiments.sqlite,
nem a consolidação estruturada, nem auditoria lexical, nem o banco de obras ou
o cache de paginação. Usa OCR atual, seleção de arquivos, aliases documentados e
os perfis editoriais preservados em `docs/fixtures/`.

```bash
python scripts/rebuild_index_search_from_raw.py \
  --manifest docs/fixtures/index_rebuild/parser_selection_20261106.json \
  --source-aliases docs/fixtures/index_rebuild/source_aliases.json \
  --volume PG021 --volume PG111 --volume PG132 --volume PL077 \
  --volume PG110 --volume PG104 --volume PO003 --volume PL217 \
  --workers 20 --out data/index_catalog/raw_search_rebuild_001
```

Sem `--volume`, processa os volumes presentes na seleção congelada (321 na receita
atual); isso não inclui automaticamente as seções descobertas em outras campanhas.
`--baseline-survey CAMINHO` é opcional e só lê o histórico para comparação após
concluir a reconstrução. `--compare-to OUT_ANTERIOR` compara dois replays completos,
incluindo OCR inventariado, extração integral, registros e evidências de candidatos.
Para testar paralelismo, repetir com `--workers 1` em outra pasta.

Os comandos individuais também estão disponíveis:

- `survey_global_index_targets.py --raw-selection MANIFESTO --source-aliases ALIASES ...`:
  reextrai diretamente do OCR sem os DBs antigos; `--raw-selection` não pode ser
  combinado com `--experiment-db`, `--structured-db` ou `--parser-run`.
- `index_candidate_search.py build --numeric-only --survey SURVEY.sqlite --out NOVO`:
  conserva as ocorrências e alternativas numéricas sem simular evidência lexical.

Execução final: `data/index_catalog/raw_search_pilot_20261107_002`.

| Medida | Resultado |
|---|---:|
| Volumes examinados para localizar números | 8 |
| Arquivos examinados para numeração | 5.815 |
| Páginas da seleção reextraídas | 71 |
| Unidades extraídas | 4.612 |
| Grupos de referências | 4.467 |
| Registros pesquisáveis (ocorrências + grupos ainda não interpretados) | 7.150 |
| Registros com candidatos físicos | 4.654 |
| Registros sem candidato | 2.496 |
| Registros que ganharam candidatos na etapa de relações | 212 |

Execuções com 20 workers (oito tarefas de volume) e 1 worker foram idênticas:
7.150 registros, 8.793 pares registro/arquivo, todos os campos de evidência,
extrações completas e inventários de fontes. As provas locais estão em
`raw_search_pilot_20261107_002/reproducibility.json` e
`raw_search_pilot_20261107_002/source_reproducibility.json`, sob `data/index_catalog/`.
Passaram 96 testes focados, incluindo a reconstrução com os bancos antigos
removidos da fixture e o filtro de intervalos de índice sem propostas antigas.

Não somar unidades, grupos e registros: uma lista gera várias ocorrências. Os
145 itens sem grupos de referências e os resíduos permanecem em
`volumes/*/raw_pages.jsonl`, ainda fora da tabela pesquisável desta receita.
PG021 não tinha páginas nessa seleção; PL077 e PO003 tinham uma página selecionada
cada, sem candidatos do parser genérico. Isso não significa ausência de índices.

### Comparação com a campanha anterior

Nos **3.572 grupos com a mesma fonte, span e referência**, o replay final preservou
todos os proprietários e conjuntos de arquivos candidatos: nenhuma perda ou adição.
A comparação está em `historical_comparison/{summary.json,changes.jsonl,by_volume.csv}`.
O arquivo de diferenças inclui grupos ausentes, adicionados e mudanças de proprietário,
não apenas alterações de destino.

Há **6.248 grupos antigos ainda não reproduzidos** nesta receita:

- PG104: 3.237 de `literal_subdivision_selected`.
- PL217: 3.011 de `consolidated`.

Os 895 grupos da leitura genérica sem correspondência exata nesses dois volumes
são interpretações alternativas, **não ganho comprovado**. A próxima integração
necessária é regenerar essas gramáticas e reaplicar sua precedência por página.
Os candidatos genéricos de PL217 não substituem o localizador especializado de
epístolas. PG110, PG111 e PG132 reproduziram integralmente os grupos do survey
comparado; isso tampouco certifica sua qualidade editorial.

O teste intermediário revelou sete pares adicionais vindos de páginas de índice
em PG104/788 e 793, porque elas não estavam na seleção genérica e uma delas tinha
texto de verbetes dentro do bloco `cabecalho`. O filtro agora usa também os
intervalos documentados dos índices, independentemente das propostas antigas.
Esses sete pares foram removidos na execução final. O teste negativo cobre uma
página de índice ausente da seleção, sem depender de inferência ou de excluir todo
cabeçalho com números isolados.

O catálogo novo permanece separado em `catalog/search.sqlite`, com FTS e proveniência.
Não houve alteração do OCR ou do catálogo ativo. A receita reconstrói a camada
genérica; ainda omite overrides estruturados, continuações revisadas, reparos de
OCR histórico e propostas especializadas de subdivisões. Essas omissões são
registradas em `rebuild.json`, e impedem confundir esta saída com o catálogo completo.

## Reconstrução vertical: extração, páginas e `ibid.` (2026-11-07)

O script `scripts/rebuild_editorial_index_pages.py` executa uma seleção de fontes
brutas, reaplica o parser regional, gera candidatos de página, reconstrói relações
de `ibid.` e consolida um novo SQLite pesquisável. Não requer o catálogo de índices
anterior. O manifesto contém identidades dos arquivos e política de escopo, não
verbetes previamente extraídos. Os spans são recalculados a partir do XML atual.

```bash
python scripts/rebuild_editorial_index_pages.py \
  --manifest docs/fixtures/index_rebuild/editorial_inheritance_pages.json \
  --root teste --workers 4 --with-destinations \
  --works-db data/patristic_indices.db \
  --estimator-db data/editorial_page_estimator.db \
  --out data/index_catalog/editorial_raw_rebuild_001
```

O resultado consultável fica em `catalog/search.sqlite`, com `items`, `candidates`
e `items_fts`. A extração literal, resíduos, estimativas e relações são preservados
nas pastas intermediárias. `rebuild.json` informa dependências e contagens.
Sem `--with-destinations`, executa apenas a extração e gera o inventário para relações.

Para verificar repetibilidade, repetir em uma pasta nova com `--workers 1` e
`--compare-to data/index_catalog/editorial_raw_rebuild_001`. A comparação inclui
todas as colunas dos registros e as evidências completas dos candidatos; normaliza
somente o caminho da pasta de saída. A disposição binária do SQLite não é comparada.

Teste executado em PG021/732, PG111/616, PG132/699 e PL077/742:

| Etapa | Resultado |
|---|---:|
| Páginas selecionadas | 4 |
| Registros literais regenerados | 610 |
| Registros com candidatos numéricos | 451 |
| Registros adicionais com candidatos herdados via `ibid.` | 93 |
| Registros com algum candidato físico | 544 (89,2%) |
| Registros ainda sem candidato | 66 |
| Pares registro/arquivo preservados | 1.194 |

Execuções completas com 1 e 4 workers produziram registros, ranks, scores e evidências
idênticos. Prova: `data/index_catalog/ibid_raw_complete_20261107_001/reproducibility.json`.
O banco reconstruído está em
`data/index_catalog/ibid_raw_complete_20261107_001/catalog/search.sqlite`.
Os 66 pendentes incluem 36 referências com `ibid.` e 30 de outros formatos.

**Limites:** seleção de quatro páginas, não seções completas nem reconstrução dos
407 volumes. Cobertura de candidatos não é precisão editorial. Os escopos deste
manifesto abrangem blocos principais das páginas selecionadas; páginas mistas
precisam de políticas regionais específicas. A localização ainda consulta
`patristic_indices.db` em modo somente leitura para contexto de obras e seções;
este teste não reconstrói essa base. O cache de observações é opcional e somente
leitura; observações ausentes são calculadas sem gravá-lo. Não houve inferência,
alteração do OCR ou promoção ao catálogo ativo.

O próximo trabalho de reconstrução integral é transformar as demais receitas
históricas dependentes de derivados em etapas executáveis, selecionando fontes,
gramáticas e regras documentadas explicitamente. Nenhuma correção deve depender
de editar à mão um registro experimental e conservar aquele banco para sempre.

## O que foi reproduzido

Cada receita foi executada duas vezes, com 1 e 4 processos e `PYTHONHASHSEED`
1 e 37, em diretórios novos, sem ler o catálogo antigo. As comparações incluem
os registros completos, evidências, candidatos, ranks e scores.

| Receita | Escopo | Resultado em cada execução | Comparação |
|---|---|---:|---|
| Seleção dos dois parser runs históricos | 3.279 páginas, 321 volumes | 256.802 entradas candidatas | Todos os registros idênticos |
| Seções internas PL096/PG095 | Plano com limites explícitos | 775 registros; 478 pares de destino | SQL lógico, JSONL e CSV idênticos |
| Seções ordinais PG031/PG065 | Plano com limites explícitos | 263 registros; 292 pares | Idênticos |
| Divisões nomeadas PG130/PG150 | Plano com limites explícitos | 132 registros; 75 pares | Idênticos |
| Capítulos PL148 | Plano com limites explícitos | 23 registros; 23 pares | Idênticos |

As 3.279 páginas resultaram em 2.127 páginas com candidatos e 1.152 sem
candidatos, sem erros de leitura. Isso não mede completude editorial: uma página
processada sem candidatos ainda pode conter material não reconhecido.
Os números das receitas se sobrepõem ao catálogo; não devem ser somados como ganho.

Provas locais: `data/index_catalog/reproducibility_20261107/verified_final/verification.json`
e os relatórios `parser_w*/verification.json` desse diretório. Incluem comandos,
seeds, Python, versões de dependências, hashes do código e das fontes, assinaturas
dos resultados e comparações. A comparação ignora disposição física do SQLite,
rowids de FTS e tabelas de metadados de execução; preserva todas as colunas de
`items` e `candidates` e a ordem dos arrays JSON.

## Reconstruir sem o banco antigo

Executar na raiz do repositório, sempre com um diretório de saída novo:

```bash
python scripts/rebuild_index_parser_selection.py replay \
  --manifest docs/fixtures/index_rebuild/parser_selection_20261106.json \
  --source-aliases docs/fixtures/index_rebuild/source_aliases.json \
  --root teste --workers 20 \
  --out data/index_catalog/raw_parser_rebuild_001
```

Esse comando escreve `pages.jsonl` e `verification.json`. O manifesto contém
somente seleção de arquivos, perfis, contexto vizinho e identidade histórica;
nenhum verbete extraído. Foi congelado dos runs
`1dfc8043e93e40a1b773d32824d8364e` e `c111c87b1a2646509eaffc44d0192e60`,
nessa ordem: o segundo substitui a página selecionada pelo primeiro.
Depois de congelada a seleção, a execução não consulta `experiments.sqlite`.
Ela pode alimentar diretamente o localizador global com `--raw-selection`, conforme
a receita acima. Ainda não substitui os overrides estruturados posteriores.

Para verificar automaticamente as cinco receitas:

```bash
python scripts/verify_index_raw_rebuild.py \
  --root teste --workers 4 \
  --out data/index_catalog/rebuild_verification_001
```

O verificador usa `--digest-only` nas duas execuções grandes: compara hashes dos
registros completos sem duplicar seus JSONLs. Mantém pequenos bancos e exports
das quatro seções para comparação. `--volume PG069` restringe apenas a seleção
genérica, útil no desenvolvimento. A prova integral acima foi feita sem filtro.

Para extrair uma seção isoladamente:

```bash
python scripts/recover_internal_index_sections.py \
  --plan docs/fixtures/pl148_chapter_sections.json \
  --root teste --workers 4 \
  --out data/index_catalog/pl148_rebuild_001
```

Não é necessário fornecer `--catalog` para essas receitas. Seu uso anterior
servia à proveniência de uma importação posterior, não à extração pelo plano.

## Fontes modificadas e correções de caminho

Foram detectadas 20 fontes com texto diferente do hash registrado na campanha.
O padrão `--input-policy current` usa o OCR atual e registra a diferença, sem
impedir a recuperação de candidatos. Repetibilidade com as mesmas fontes atuais
não implica igualdade com a extração antiga.

Quatro caminhos antigos estavam ausentes: PG141/530 e PL123/296,298,398.
As correções já constavam de `docs/historico/2026/multimodal/alphabetical_reviewed_repairs.md`, seção
“2026-11-05 — Caminhos de OCR ausentes em PG141 e PL123”. Agora estão explícitas
em `source_aliases.json`, com sua evidência. Não houve procura automática por
um arquivo de nome parecido nem alteração do OCR.

`--input-policy exact` é uma opção de diagnóstico: recusa fontes alteradas,
identidade desconhecida ou alias, e marca a execução como incompleta. Não é uma
condição para disponibilizar candidatos pesquisáveis. Duas execuções com os mesmos
erros não recebem status de reprodução verificada.

O teste foi feito no mesmo caminho raiz do corpus. IDs e proveniência existentes
ainda contêm caminhos absolutos; igualdade após mover o corpus para outra máquina
não foi demonstrada. Preservar o código correspondente também é necessário:
o hash detecta alterações, mas não substitui o versionamento do código.

## Dependências antigas que ainda precisam ser eliminadas

O inventário está em
`docs/fixtures/index_rebuild/campaigns_20261106.json`.
Todas as dependências diretas listadas estavam presentes nesta auditoria.
O inventário é uma descrição das receitas e lacunas, não um executor completo.

| Camada | Dependência restante |
|---|---|
| Base histórica: 333.249 registros | Replay genérico já conectado ao survey e à busca numérica; faltam precedência dos overrides e reconstrução da auditoria lexical para reproduzir a base completa |
| Overrides estruturados | Seleção de 480 páginas, propostas de recuperação e continuidade; reconstruir seleção/gramáticas sem depender de propostas antigas |
| Reparos de contexto | Review, survey e três overlays; recriar na ordem original |
| OCR histórico | Fixar IDs das leituras e preservar transcrições/revisões; novas versões não podem mudar silenciosamente um replay histórico |
| Relações editoriais, epístolas, crônica | Extração base e mapas; scripts existem, mas não houve prova de reconstrução da cadeia inteira |
| Relações após reparos | Exigem o estado intermediário após a primeira localização, antes dos suplementos regionais |
| Regiões antes ausentes | Seleção dependia dos volumes ausentes no catálogo intermediário; usar o catálogo final mudaria a seleção |
| Atualização PO003 | Reutiliza seleção regional e atualização apenas dos itens sem destino; ordem importa |

Foi removida uma dependência incidental: `review_index_catalog_parsers.py` não
abre mais um suplemento antigo por padrão. `--previous` continua disponível
explicitamente para estatísticas comparativas. Em reparos, `--previous-supplement`
e, nas epístolas, `--previous-relations` também são comparações, não fontes de
extração; não precisam virar uma cadeia de cópias históricas.

Para repetir o inventário ou comparar dois bancos novos:

```bash
python scripts/audit_index_regeneration.py audit \
  --manifest docs/fixtures/index_rebuild/campaigns_20261106.json \
  --out data/index_catalog/regeneration_dependencies_001

python scripts/audit_index_regeneration.py compare CAMINHO_A.sqlite CAMINHO_B.sqlite \
  --out comparacao.json
```

O inventário relata disponibilidade, sem certificar reprodução por mera existência
dos arquivos. A prova executada das quatro receitas está no verificador separado.

## O que preservar

O inventário específico de decisões, arquivos para salvar e ordem de reaplicação
está em [Overrides específicos dos índices](index_specific_overrides.md).

- OCR atual e históricos `ocr_versions.db`/`tesseract.db`: fontes, não caches.
- Código, receitas e limites revisados em `docs/fixtures/`.
- Evidências manuais e decisões editoriais que não resultam de regras automáticas.
  Sete arquivos pequenos foram preservados em
  `docs/fixtures/index_rebuild/historical_assertions/`, com origem e hash em
  `preserved_inputs.json`: quatro perfis, registro de problemas da fonte,
  continuações revisadas e quatro ocorrências de reparo visual. São insumos
  históricos preservados, não novas certificações nem um snapshot do corpus.
- Até demonstrar a cadeia completa, os intermediários explicitamente listados
  como dependências ainda têm valor. Esta auditoria não autoriza descartá-los.

Os bancos e exports das receitas já verificadas são derivados regeneráveis.
O próximo passo concreto é ligar os overrides estruturados à rota bruta do survey;
depois executar localização e consolidação na ordem registrada,
comparando por ocorrência, referência e destino. Só após essa prova será correto
declarar o catálogo inteiro reconstruível sem os bancos das campanhas anteriores.

Validação de código: 101 testes focados passaram, incluindo mudança de OCR,
precedência de seleções, aliases, replay paralelo, conservação das evidências e
detecção de diferenças de ranking.

## Aberturas de PG104 e PL217: gramáticas reproduzíveis (2026-11-07)

Foram examinados os fac-símiles PG104/777 e /806 e PL217/008, /585 e /600.
As evidências e algoritmos estão em [PG104](../../historico/2026/pg/pg104_opening_grammar.md) e
[PL217](../../historico/2026/pl/pl217_opening_grammar.md), incluindo os caminhos das imagens e do OCR.
As duas implementações Python contêm comentários explicando reconhecimento,
fronteiras, referências e limites das inferências.

- PG104/Bibliotheca: números internos intercalados no texto latino, com `a/b`.
- PG104/Syntagma: outro sistema de números internos, independente da Bibliotheca.
- PL217: índice de incipits; primeiro número = livro, segundo = epístola.
  Suplemento, registro imperial e apêndice permanecem séries distintas.
  A folha de rosto descreve quatro tomos bibliográficos, sem convertê-los
  automaticamente em livros do índice ou volumes físicos da Patrologia.

O executor não depende de bancos históricos: lê OCR atual, a seleção de seções
e as gramáticas. A receita está em
`docs/fixtures/index_rebuild/index_openings_pg104_pl217.json`.

```bash
python scripts/study_index_openings.py \
  --plan docs/fixtures/index_rebuild/index_openings_pg104_pl217.json \
  --workers 4 \
  --out data/index_catalog/opening_grammars_nova_execucao
```

Use um diretório de saída ainda inexistente. Produz `extraction.sqlite` com WAL,
`pages.jsonl`, `entries.jsonl` e `summary.json`. O SQLite contém seções, páginas,
entradas, grupos de referências, resíduos e FTS5 sobre texto/referência. Cada
ocorrência mantém arquivo, hash e spans; a evidência da abertura é armazenada
com a seção. Uma abertura contraditória não recebe silenciosamente o sistema
numérico herdado. Resíduos continuam disponíveis para pesquisa e recuperação.

Resultado em `data/index_catalog/opening_grammars_20261107_002`:

| Seção | Páginas físicas | Registros candidatos | Grupos de referências |
| --- | --- | ---: | ---: |
| PG104/Bibliotheca | 777–805 | 4.214 | 4.214 |
| PG104/Syntagma | 806–809 | 377 | 377 |
| PL217/incipits | 585–600 | 3.648 | 3.648 |
| Total | 49 páginas | 8.239 | 8.239 |

Execuções com 1 e 4 processos tiveram o mesmo conteúdo lógico:
`aba3f324bbac8cf4d2d98f7e8ad7ff3b774c263fb38ae6fe868747a8fdf8fdf4`.
Como os caminhos absolutos fazem parte da proveniência, essa igualdade foi
comprovada no mesmo diretório do corpus. 151 testes focados passaram, incluindo
serial/paralelo, sistemas numéricos, preservação de fontes e página mista.

Essas contagens não são novos acréscimos ao catálogo ativo nem recall certificado:
incluem material já extraído anteriormente. Em PG104, 3.207/3.237 ocorrências
históricas coincidem em span, referência e proprietário; 30 requerem tratar os
recortes/contextos anteriores. Em PL217, as onze junções históricas revisadas
não são reaplicadas implicitamente. A divergência visual `XVI,35` versus OCR
`XVI,55` em PL217/585 está documentada, sem sobrescrever o OCR.

Esta etapa estrutura a convenção editorial e suas ocorrências. A conexão dessas
saídas aos mapas de destinos e à precedência da seleção global permanece como
próxima etapa; o catálogo ativo e os bancos canônicos não foram modificados.

## Consolidação posterior: paginação e herança (2026-11-07)

As camadas já calculadas de paginação estimada e ibid. foram incorporadas
incrementalmente ao catálogo experimental: **45.008 itens adicionais com
candidatos**, mantendo 378.043 itens totais. A fila ativa caiu para **34.656**.
Isso não incorpora ainda as novas extrações PG104/PL217 da seção anterior.

Receita: `docs/fixtures/index_rebuild/merge_numeric_ibid_20261107.json`.
Executor: `scripts/merge_index_recovery_candidates.py`.
Reexecução, ordem das etapas, dependências e verificações:
[Consolidação numérica e de ibid.](../../historico/2026/recuperacao/index_numeric_ibid_consolidation.md).
A repetição foi verificada sem duplicatas; não houve cópia integral do banco.

## Conexão posterior das gramáticas de abertura (2026-11-07)

`scripts/connect_index_opening_grammars.py` conecta a extração PG104/PL217
aos mapas da Bibliotheca, do Syntagma e dos livros/epístolas, reconciliando
ocorrências existentes. A receita preservada é
`docs/fixtures/index_rebuild/connect_opening_grammars.json`.

A aplicação trouxe 1.759 novos itens, dos quais 1.349 têm candidatos físicos,
e 3.890 pares item/arquivo adicionais. O catálogo passou a 379.802 itens,
344.736 com candidatos e 35.066 pendentes. As etapas anteriores deste
documento são retratos históricos e não devem ser somadas novamente.

Também materializa os títulos e tipos das três seções, vinculando 8.758
registros antigos/novos às aberturas. A auditoria global de classificação
fica em `scripts/audit_index_section_provenance.py`.

Comandos, fontes visuais, limites, conservação e estatísticas:
[Conexão das gramáticas aos destinos e às seções](../../historico/2026/recuperacao/index_opening_target_connections.md).
Isso demonstra a reaplicação dessas camadas, não a reconstrução integral das
dependências históricas do catálogo base.

## Identificação regional da origem dos verbetes (2026-11-07)

`scripts/connect_index_source_sections.py` relê títulos e regiões no OCR atual,
associando os itens por spans e preservando alternativas por cabeçalho/página.
A seleção reproduzível está em
`docs/fixtures/index_rebuild/index_source_section_selection.json`.
O inventário regional antigo participa somente da seleção inicial; a receita
congelada permite repetir esta camada sem manter seus bancos intermediários.

Foram lidas 4.944 páginas: 370.961 itens receberam título/seção candidato,
dos quais 249.432 receberam tipo específico nesta camada. Restaram 8.841 sem
evidência regional. Essas são associações aos itens existentes, não novos
verbetes ou destinos. Os totais do catálogo permaneceram 379.802 itens e
344.736 com candidatos físicos.

Algoritmo, contraexemplos, limites, comandos e consulta SQL:
[Proveniência regional dos verbetes](index_source_section_provenance.md).

A ampliação `_005` reconhece títulos franceses, markup tipográfico legado e
cabeçalhos alternados com concordância dos dois arquivos vizinhos. Acrescentou
3.385 itens com seção e 14.137 com tipo específico, na mesma população. O catálogo
combinado tem 375.900 itens com título/seção e 268.254 com tipo específico.
`--baseline CAMINHO/sections.sqlite` produz comparação por item e volume; a
reconstrução funciona sem esse baseline. Integrações entre execuções reutilizam
vínculos idênticos em vez de duplicá-los. Destinos físicos não foram alterados.

## Sete volumes descobertos nas aberturas — 2026-11-07

`recover_reviewed_index_sections.py` reconstrói do OCR atual as 28 seções de
PG114, PO002, PO007, PO008, PO011, PO013 e PO018. Usa os três manifestos
`docs/fixtures/index_rebuild/{pg114_index_sections,po_missing_index_sections,po_named_index_sections}.json`.
A opção `--catalog` é dispensável para reconstrução; 5.685 registros foram
reproduzidos sem o banco anterior e incorporados ao catálogo experimental.
Comando, auditoria independente dos resíduos e procedimento de incorporação:
[reviewed_missing_index_recovery.md](../../historico/2026/recuperacao/reviewed_missing_index_recovery.md).
Preservar esses manifestos e suas notas de origem; as saídas são regeneráveis.

## Destinos das sete famílias revisadas — 2026-11-07

`scripts/locate_reviewed_index_sections.py` reconstrói os mapas de PG114 e PO,
incluindo remissões entre volumes e documentos nomeados. Consome a extração
regenerada por `recover_reviewed_index_sections.py`; `--catalog` continua
opcional, sem dependência dos bancos históricos para construir os destinos.
O manifesto adicional `docs/fixtures/index_rebuild/reviewed_po_target_scopes.json`
registra limites e títulos de origem dos fascículos PO. As gramáticas de números
internos e documentos são código documentado nos módulos de localização.

Resultado incorporado: 5.534 registros ganharam candidatos, 11.917 ligações;
catálogo com 351.205/386.436 registros com destino candidato. O replay com um
worker sem catálogo reproduziu a saída da execução com pool de 20. Hashes
registram a versão, sem bloquear a releitura de OCR corrigido. Alterações nos
literais devem passar pela extração/reconciliação de ocorrências.

Comandos completos, evidências, limites e verificação:
[reviewed_index_target_links.md](../../historico/2026/recuperacao/reviewed_index_target_links.md).
Preservar os manifestos e o código; os mapas e bancos desta camada são derivados.
Isso não declara regeneráveis todas as dependências históricas de outras camadas.

## Gramáticas e páginas faltantes em volumes representados — 2026-11-07

Os planos `pg091_lexical_sections.json`, `pl005_roman_pair_sections.json` e
`pg122_analytic_sections.json`, em `docs/fixtures/index_rebuild/`, reproduzem
8.146 ocorrências em cinco seções a partir do OCR atual. A reconstrução independe
do catálogo. O novo `scripts/select_missing_index_pages.py` compara fontes
físicas depois da extração completa e prepara apenas páginas ainda ausentes;
assim mantém o contexto de herança sem saltar volumes inteiros já representados.
Foram incorporados 4.615 registros novos ao experimento, sem novos destinos.
Receita, diferenças entre os namespaces e limites:
[index_grammar_expansion.md](../../historico/2026/parser/index_grammar_expansion.md).

## Localizadores das gramáticas ampliadas — 2026-11-07

`locate_reviewed_index_sections.py` também atende os namespaces Gudiano,
livro/capítulo de Arnóbio e números internos de Cedreno. Reconstitui os mapas
diretamente dos corpos de PG091, PL005, PG121 e PG122. Não exige o catálogo
para reconstruir candidatos; integração é separada e aditiva. Na rodada de
4.615 novos registros, 4.556 ganharam arquivos candidatos e 11.705 vínculos.
Receita e pendências: [grammar_expansion_target_links.md](../recuperacao/grammar_expansion_target_links.md).

## Prioridades PL003, PL098, PG058 e autores de PL218 — 2026-11-07

`locate_priority_index_sections.py` seleciona ocorrências existentes sem destino
e aplica três convenções documentadas nas aberturas: tomos de Tertuliano,
números internos de Cenni e páginas entre colchetes de Crisóstomo. Os mapas
derivam diretamente do OCR; o snapshot da seleção permite replay independente.
Foram acrescentados candidatos a 5.365 registros, com 10.562 ligações.

O plano `docs/fixtures/index_rebuild/pl_corpus_index_sections.json` reconstrói
2.417 registros em 21 páginas do índice III de autores de PL218, distinguindo
datas, tomos, colunas e remissões. O seletor por página incorpora somente
fontes ainda ausentes. Origem, limites, duplicações de OCR e comandos:
[priority_index_recovery.md](../../historico/2026/recuperacao/priority_index_recovery.md).

O localizador `pl_corpus_author_targets` lê o cache editorial existente em modo
readonly e valida números inteiros nos cabeçalhos atuais dos arquivos candidatos.
Essa conexão acrescentou destinos a 1.624 dos novos registros de PL218, com
2.578 ligações. A documentação inclui a regeneração do cache a partir do OCR e
a negativa `9:9` que não deve ser interpretada como coluna 9.

## Cabeçalhos vizinhos de destinos PL218 — 2026-11-07

O localizador v3 acrescenta sequências locais verificadas no OCR atual, com
interpolação e extrapolação limitada a dois arquivos. A seleção aditiva
incorporou mais 443 registros localizados e 744 vínculos, sem substituir os
anteriores. Receita e amostras: [pl_corpus_neighbor_targets.md](../../historico/2026/pl/pl_corpus_neighbor_targets.md).
Preservar também `docs/fixtures/index_rebuild/pl_corpus_neighbor_reviews.json`:
documenta a exclusão visual de Warnaharius, cujo tomo LXXX foi lido LXX pelo
OCR. Esse conhecimento não pode ser reconstruído apenas do OCR defeituoso.

## Auditoria onomástica e três frentes mecânicas — 2026-11-07

`audit_onomastic_pending.py` separa pendências por evidência de tipo, leitura,
interpretação, herança e mapas. Escopos e exceções documentados ficam em
`docs/fixtures/index_rebuild/onomastic_scope_reviews.json`.
As gramáticas `onomastic_extraction_recovery`, `onomastic_numeric_recovery` e
`onomastic_cross_references` acrescentaram872 ocorrências PL074 e candidatos
para99 registros PO015/PL218. Planos, limites, saídas e comandos:
[onomastic_recovery_campaign.md](../onomasticos/onomastic_recovery_campaign.md).
