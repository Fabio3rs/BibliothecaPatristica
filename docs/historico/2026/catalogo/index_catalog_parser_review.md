# Revisão global dos índices existentes com os parsers mecânicos

Campanha de 2026-11-06, posterior a `context_repairs_002`.
Entradas e bancos de origem foram abertos somente para leitura. Saídas finais:

- `data/index_catalog/parser_review_global_002/`: auditoria, sinais e propostas.
- `data/index_catalog/context_repairs_global_002/`: suplemento pesquisável.

As saídas globais `_001` são preliminares. Para consultar, use o suplemento
global `_002` **no lugar** de `context_repairs_002`, nunca os dois simultaneamente:
eles substituem vários dos mesmos IDs.

## População examinada

O catálogo contém 333.249 registros de busca, 273.103 grupos, 227 volumes/partes
e 2.215 páginas de origem. Isso não representa extração completa dos 407 volumes.
O auditor inclui registros já associados a destinos, além dos pendentes.

O survey forneceu evidências de 272.948 grupos em 2.212 páginas. As fontes foram
lidas em pool de 20 workers, sem erros de leitura. Os 155 grupos restantes
(377 registros) estão explicitamente em `missing_groups`; ausência nesse survey
não demonstra ausência no impresso nem erro do registro especializado.

| Correspondência da referência com OCR atual | Grupos |
| --- | ---: |
| Span literal e hash coincidem | 271.137 |
| Página mudou, mas span literal local continua exato | 43 |
| Span literal já não coincide | 1.768 |

Mudança do hash não bloqueia os 43 casos localmente coincidentes. Nos 1.768
restantes, não se transfere a referência para outro trecho por suposição.
Uma mudança de OCR, offsets antigos ou erro anterior de extração podem explicar
a divergência; esta rodada não escolhe automaticamente uma dessas causas.

## Sinais encontrados

| Sinal | Grupos | Registros de busca |
| --- | ---: | ---: |
| Várias fronteiras aparentes dentro do proprietário | 1.513 | 2.625 |
| Uma fronteira aparente, suficiente para esconder dois verbetes | 3.528 | 5.412 |
| Romano no fim do proprietário | 32.460 | 39.668 |
| Número no fim do proprietário | 10.374 | 18.200 |
| Várias cláusulas numéricas, inclusive na mesma linha | 1.705 | 2.787 |
| Proprietário com mais de 500 caracteres | 593 | 685 |

Os sinais se sobrepõem. São suspeitas de formato/contexto, não contagens de erros
certificados. Existem notas longas legítimas, anos biográficos, números de livros
e capítulos e entradas com sublemas. Ao todo, 48.090 grupos receberam algum sinal
ou divergência de span.

Dos 5.040 grupos com fronteiras e referência ainda coincidente com o OCR,
1.880 passaram pela verificação de formato para segmentação literal; 3.160
permaneceram propostas de revisão. O parser numérico encontrou 587 propostas de
recuperação de prefixo de lista, mantidas na auditoria, sem gerar referências
duplicadas na busca. Uma integração futura deve separar cada ocorrência do
prefixo antes de adicioná-la ao catálogo.

## Ganho na visão pesquisável

| Operação | Registros |
| --- | ---: |
| Romano separado do proprietário e apresentado junto à referência | 26.595 |
| Proprietário resegmentado em cláusulas locais | 3.571 |
| Total de substituições, conservando IDs | 30.166 |
| Cláusulas adicionais em relação ao catálogo base | 4.621 |
| Ligações candidatas anteriores preservadas | 51.437 |
| Novas ligações físicas | 0 |

O suplemento contém 34.787 linhas: 30.166 substituições e 4.621 cláusulas
adicionais. Não se deve somar as substituições ao total do catálogo. Cláusulas
podem representar subverbetes e fragmentos; estas contagens não certificam lemas
impressos únicos nem medem recall do impresso.

As substituições abrangem 142 volumes e as cláusulas adicionais, 116. Estas se
concentram em PG110 (941), PL128 (902), PG143 (411), PG002 (235), PG016.03 (200)
e PL143 (187). São contagens de propostas, não uma comparação de precisão entre volumes.

Comparação com o piloto anterior:

- As 371 substituições anteriores foram mantidas, sem mudança de rótulo/referência.
- Houve 29.795 substituições adicionais.
- Das 192 cláusulas anteriores, 191 foram mantidas e uma foi retirada da nova visão.
- Há 4.430 cláusulas novas além daquelas 191.

A retirada foi a proposta que juntava `Λέα` e `Λειχούδης` sob a referência `882`,
em PG110/655. A omissão numérica do OCR tornava a fronteira incerta. A referência
original clara, `λείψανα τῶν ἁγίων → 654`, continua corrigida; o problema de uma
cláusula vizinha não bloqueia as demais. As duas propostas globais com fronteira
local incerta ficam no relatório, sem virar registros filhos da busca.

Os destinos anteriores continuam disponíveis como candidatos. Quando se modifica
o proprietário, a evidência lexical antiga pode corresponder ao rótulo anterior:
os metadados assinalam `preserved_destination_evidence_predates_owner_repair` e
`destination_scores_not_recomputed`. Não se declara nova validação semântica.

## Algoritmos e limites editoriais

- `catalog_parser_review.py`: lê registros e evidências, confere spans, classifica
  sinais e reaplica os parsers por página em paralelo. Não varre todo o corpus OCR.
- `roman_owner_context.py`: recupera romano contíguo, preserva alternativas e
  não converte o romano em identificador de volume/edição.
- `line_entry_recovery.py`: segmenta proprietários e listas com spans absolutos,
  cobertura e relações de contexto principal/sublema.
- `line_recovery_eligibility.py`: reconhece a família de listas literais e recusa
  aplicação automática quando há anos, qualificadores como `cap.`, `§`, `Socr.`,
  tipografia numérica especial ou estrutura não contabilizada. Não usa whitelist
  de volumes. A incerteza localizada em uma cláusula pode excluir só aquela
  cláusula, mantendo as demais e seus índices originais.
- `numeric_owner_context.py`: propõe recuperar números deixados no proprietário
  quando há continuação literal por vírgula/ponto e vírgula no mesmo bloco.
  Números em títulos, anos e referências anteriores ficam ambíguos.
- `index_context_repairs.py`: aplica a fila em suplemento, deduplica por ocorrência,
  conserva candidatos e compara com a execução anterior. A carga foi ajustada
  para ler o catálogo uma vez, em vez de uma varredura para cada página.

Mesmo `770, 9` preservado como lista literal pode significar página/linha. A
verificação de formato autoriza segmentação textual, nunca a conversão automática
de cada número em página. Os mapas de seção ainda precisam interpretar a notação.

## Conferências visuais pontuais

[PG002/637](../../../../teste/PG002/images/PG002-637.png) confirma `Ἀαρών 66, 350, 405`:
o `66` pertence à lista, não ao nome. A própria abertura diz
`Revocatur Lector ad notas numerales crassiori charactere in textu positas`.
Portanto, há remissão a marcas numéricas destacadas no texto; a leitura da lista
não prova correspondência com páginas Migne.

[PG067/855](../../../../teste/PG067/images/PG067-855.png) confirma:

- `Ephraem Syrus obiit circa annum 378. Soz. 119.`
- `Epiphanius diem supremum obiit anno 402. Socr. 330.`

`378` e `402` são anos biográficos. Aplicar o parser genérico sem distinguir o
formato criaria falsas referências. Esses casos agora são contraexemplos testados.
As imagens, hashes e observações estão em `visual_checks.json`. A amostra é
dirigida e revisada pelo assistente, não uma estimativa independente de precisão.

## Reexecução

Após atualizar OCR e, se os offsets mudarem, a extração de origem:

```bash
python scripts/review_index_catalog_parsers.py \
  --catalog data/index_catalog/search_candidates_002/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004/survey.sqlite \
  --previous data/index_catalog/context_repairs_002/search.sqlite \
  --workers 20 --out data/index_catalog/parser_review_global_003

python scripts/repair_index_context.py \
  --patterns data/index_catalog/parser_review_global_003 \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --relations-db data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --relations-db data/index_catalog/pl217_epistle_destinations_007/relations.sqlite \
  --relations-db data/index_catalog/pl027_chronicle_destinations_005/relations.sqlite \
  --previous-supplement data/index_catalog/context_repairs_global_002/search.sqlite \
  --out data/index_catalog/context_repairs_global_003
```

`--volume` pode ser repetido no auditor para desenvolvimento com subconjuntos.
Todas as saídas devem ser novas. Os bancos experimentais usam SQLite WAL; os
manifestos registram fontes, hashes e versões de código. Na auditoria,
`findings.jsonl` conserva propostas e motivos de abstenção; `occurrences.jsonl`
é a fila consumida pela integração. `comparison.json` mostra o delta do suplemento.

Busca usando a execução pronta:

```bash
python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --supplement-db data/index_catalog/context_repairs_global_002/search.sqlite \
  --query 'Ἄβελ'
```

O suplemento histórico `historical_source_reconciled_002` pode continuar sendo
consultado separadamente com outro `--supplement-db`. As três camadas de destinos
acima podem ser passadas à busca com `--relations-db` para os registros não
substituídos. Regere o suplemento quando novas camadas de destino forem produzidas.

Validação: 92 testes focados passaram, incluindo fronteiras entre blocos, anos,
qualificadores, hierarquia, retirada de cláusula incerta sem perda das demais,
deduplicação e preservação dos dados de origem. A auditoria e o suplemento passaram
`PRAGMA quick_check`. Não houve inferência externa nem escrita em bancos canônicos.
Uma conferência posterior das 34.787 linhas verificou 39.408 spans literais em
733 arquivos, sem divergências, e consultou `Ἄβελ`, `Δάξυμον` e `Jonathas` pela
busca combinada. Evidência em `context_repairs_global_002/verification.json`.
Isso verifica aderência ao OCR disponível; não demonstra completude do fac-símile.
