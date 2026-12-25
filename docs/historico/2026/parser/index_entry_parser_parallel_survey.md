# Varredura paralela experimental de verbetes

Atualização: `--discovery-manifest` permite processar fontes descobertas fora do
cadastro, validando hashes/spans e mantendo ownership incerto. Ver
[cobertura e descoberta](../catalogo/index_coverage_experiment.md) para comandos e resultados
da expansão aos demais volumes.

Implementada e executada em 2026-11-05. Reutiliza o
[protótipo de PG069](../pg/pg069_entry_parser_experiment.md), com banco separado,
comparação literal e amostragem reproduzível. Não é um extrator universal nem
uma etapa de importação. Nenhuma API ou sessão de agente é executada pelo script.

Atualização: os volumes PO agora selecionam automaticamente a
[especialização `po-auto-v1`](index_parser_po_specialization.md). Os resultados
e perfis genéricos descritos abaixo correspondem à varredura histórica `_002`.

## Escopo e perfis

`--all-volumes` seleciona a união de:

1. Arquivos de origem registrados nas entradas do SQLite, inclusive fora dos
   intervalos atuais das seções.
2. Arquivos físicos dos intervalos das seções cadastradas, inclusive páginas
   que não possuem verbetes registrados.

O inventário considera os caminhos físicos das seções, não `page_start` ou
`page_end` editoriais. Lista apenas os diretórios dos volumes selecionados;
não lê o corpus completo. Um caminho antigo é procurado pelo mesmo basename
no `--root` escolhido. Arquivos inexistentes ou múltiplos arquivos com o mesmo
sufixo físico são registrados para revisão, sem substituir silenciosamente.

Isso **não descobre índices de volumes ausentes do cadastro**. Intervalos do
banco são candidatos de localização e podem conter prosa, errata, ordo rerum
ou outras regiões. Não constituem prova de ownership.

- `pg069`: aplicado somente a PG069/740–744, perfil com casos de desenvolvimento
  inspecionados; ainda não importável.
- `generic-literal-experimental`: reconhece algumas terminações e remissões,
  preservando spans e resíduos. Toda unidade recebe `unvalidated_profile`.
  Não herda a seção Glaphyra nem os vínculos de contexto específicos de PG069.
  `references_raw` pode ser apenas uma cauda incorreta; o trecho integral
  `entry_raw` é preservado para comparação.

O reconhecimento de `ORDO RERUM` em cabeçalhos aceita numeração antes do título.
Resíduos fora desse limite permanecem registrados. Outros limites e formatos
ainda precisam de perfis específicos.

## Banco e execução

Código: `tools/indexing/entry_parser_bulk.py` e CLI
`scripts/survey_index_entry_parser.py`. Um `ProcessPoolExecutor` com `spawn`
processa páginas e compara literais. O coordenador mantém até `2 × workers`
tarefas em voo e é o único escritor do SQLite experimental em modo WAL.

O banco original abre com `mode=ro` e `query_only=ON`, dentro de uma transação
de leitura para obter o inventário e os registros de comparação. Os workers
recebem cópias desses registros, sem conexão ao banco original. Há proteção
contra usar o mesmo arquivo, symlink/hardlink ou outro banco já existente sem
a marca do experimento como destino. `ocr_versions.db` não é usado.

Tabelas do banco experimental:

| Tabela | Conteúdo |
| --- | --- |
| `runs` | Configuração, versão, hash do inventário, seed, data e estado da execução |
| `tasks` | Resultado completo por fingerprint, incluindo página, resíduos, eventos, diff e cópia dos registros antigos |
| `run_pages` | Fontes, volumes, arquivos físicos, perfil, hashes, motivos da seleção e metadados das seções |
| `candidates` | Unidades e comparações consultáveis por situação |
| `reviews` | Espaço reservado para avaliações explícitas; não preenchido automaticamente |

O fingerprint incorpora hashes do código e dependências locais, OCR, perfil,
origem, inventário de seção e registros antigos usados no diff. `--resume`
cria uma nova execução e reutiliza tarefas compatíveis de execuções anteriores,
inclusive interrompidas. Erros não são reaproveitados. Alterações nas fontes,
nos registros comparados ou no código invalidam o cache correspondente.

O diff usa origem e texto literal normalizado, sem destinos. A indexação das
combinações de 2–4 registros é feita uma vez por página e não permite junções
entre seções diferentes. Nenhuma concordância literal equivale a validação
semântica ou aprovação de reparo.

```bash
python scripts/survey_index_entry_parser.py \
  --all-volumes --workers 4 --resume \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --seed 42 --sample-per-stratum 2 \
  --verbose --out data/index_entry_parser/all_registered_003
```

Para um subconjunto, substituir `--all-volumes` por `--volume PG113`
e/ou outras ocorrências de `--volume`. `--limit N` limita arquivos físicos;
o padrão zero percorre todo o inventário selecionado. Usar diretório de saída
novo em cada execução.

## Resultado da execução completa

Execução válida após o ajuste de fronteira:
`data/index_entry_parser/all_registered_002/`, run ID
`d708274791f1403c91604200db9e386e`.

| Medida | Quantidade |
| --- | ---: |
| Volumes cadastrados selecionados | 87 |
| Arquivos selecionados | 1.101 |
| Arquivos com candidatos | 437 |
| Arquivos lidos sem candidatos | 660 |
| Arquivos inexistentes | 4 |
| Unidades candidatas | 44.116 |
| Resíduos preservados | 6.656 |
| Concordâncias literais únicas sem aviso de segmentação | 3.168 |
| Possíveis recomposições de registros sem aviso de segmentação | 124 |
| Unidades com ambiguidade sinalizada | 10.697 |
| Itens sorteados para revisão | 443 |

Os 660 arquivos sem candidatos não foram extraídos com sucesso: incluem
fronteiras, formatos não reconhecidos e ausência de terminações compatíveis.
O resultado é um levantamento de comportamento do parser, não 44.116 verbetes
corretos. Dos 1.101 arquivos, 1.096 usam o perfil genérico não validado.
Os 124 candidatos de recomposição incluem os 87 do ensaio PG069; não são
124 correções confirmadas.

Fontes ausentes: PG141/530 e PL123/296, 298, 398 (caminhos completos nos
resultados de erro). Uma seção, `PG066:alpha:addressee:001`, não tem intervalo
físico utilizável; a ocorrência está em `config.json`. As origens individuais
de entradas são consideradas independentemente desse intervalo.

A execução `all_registered_001` foi preservada como histórico anterior ao
ajuste dos cabeçalhos numerados de `ORDO RERUM`.

## Amostragem para comparação

Cada execução grava `config.json`, `summary.json`, `sample.json` e `sample.md`.
O sumário contém contagens por volume. A amostra sorteia uniformemente, sem
reposição, até N itens **por volume e situação de comparação**, além de grupos
de resíduos e páginas sem candidatos/erros. A seed e o tamanho de cada estrato
são registrados. A ordem de conclusão dos workers não influencia o sorteio.

Cada item inclui origem, arquivo físico, perfil, ID/fingerprint, trecho,
linhas/spans quando disponíveis, sinais de ambiguidade e registros anteriores
alinhados. O fac-símile só é listado se o arquivo PNG com o mesmo basename
realmente existe. Não se infere um caminho alternativo de imagem.

Para gerar outro sorteio sem refazer parsing:

```bash
python scripts/survey_index_entry_parser.py \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --sample-run d708274791f1403c91604200db9e386e \
  --seed 73 --sample-per-stratum 2 \
  --out data/index_entry_parser/review_seed73_002
```

Essa operação abre o banco experimental somente para leitura. Para revisar,
conferir o texto na origem/fac-símile, registrar `verdict` e `review_notes` na
cópia de `sample.json`, distinguindo leitura, segmentação, atribuição e contexto.
Não considerar a versão atual do DB como gold. Não há importação automática
dessas avaliações nem reparos no banco real.

Uma amostra estratificada não permite calcular precisão global por média simples:
os estratos têm populações diferentes. Também é necessário examinar resíduos e
páginas sem candidatos para avaliar omissões; candidatos isolados não medem recall.

## Formatos investigados e testes

Três subagentes inspecionaram 19 páginas de oito volumes, offline, como solicitado:

- [PL010 e PG110](index_parser_formats_editorial.md): tomo/Verona, página/linha,
  namespace Leo e mudanças de índice no mesmo arquivo.
- [PG148, PG113 e PG066](index_parser_formats_greek.md): qualificadores, nomes,
  subentradas narrativas, índices de autores e frequências `bis`/`sexies`.
- [PG040, PG127 e PO022](index_parser_formats_misc.md): concordância, referências
  sem vírgula, hierarquia, página/linha em subscrito e escrita siríaca.

Os testes desses catálogos documentam também **falhas esperadas do perfil
genérico**; passar na suíte não significa que esses formatos foram resolvidos.

```bash
python -m pytest \
  tests/test_index_entry_parser_experiment.py \
  tests/test_entry_parser_bulk.py \
  tests/test_entry_parser_formats_editorial.py \
  tests/test_entry_parser_formats_greek.py \
  tests/test_entry_parser_formats_misc.py -q
```

Resultado: **60 testes passaram**. Inclui execução real da CLI com dois workers,
WAL, proteção do banco original, retomada por fingerprint, invalidação por mudança
de OCR, seleção de origens fora de intervalos, ambiguidade de nomes de arquivo,
amostragem determinística com resíduos/páginas vazias e fronteira ORDO numerada.
Nenhum teste usa API paga. Nenhuma inferência ou mutação do banco original ocorreu.
