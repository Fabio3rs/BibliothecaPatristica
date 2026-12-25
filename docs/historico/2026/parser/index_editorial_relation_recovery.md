# Recuperação de herança editorial e âncoras qualificadas

Implementação: `tools/indexing/editorial_relation_recovery.py`; CLI:
`scripts/recover_index_editorial_relations.py`. Versão `editorial-relations-v1`.

Continuação: [mapa de livro/epístola para os destinos de PL217](../pl/pl217_epistle_destinations.md).
A consulta agora permite repetir `--relations-db` para combinar as duas recuperações.

## Resultado em 6 de novembro de 2026

Entrada: catálogo `data/index_catalog/search_candidates_002/search.sqlite` e inventários
de `data/index_entry_parser/global_targets_20261106_004`. Saída final desta rodada:
`data/index_catalog/editorial_relations_global_003/`.

| Medida | Antes | Depois, com banco complementar |
| --- | ---: | ---: |
| Itens pesquisáveis | 333.249 | 333.249 |
| Itens com algum destino candidato | 252.533 | 266.609 |
| Itens somente com fonte de índice | 80.716 | 66.640 |
| Cobertura com algum destino | 75,78% | 80,00% |

Foram examinados 20.487 grupos relevantes nos resultados já extraídos. A execução
percorreu os dados dos 227 volumes presentes no catálogo, com ganhos em 176 deles.
Isso não equivale à extração completa dos 407 volumes/partes do corpus.

- 14.076 itens ganharam candidatos navegáveis, acrescentando 40.164 ligações.
- 8.837 desses itens têm pelo menos um candidato sustentado por herança de `ibid.`;
  os demais ganhos vêm de âncoras numéricas explícitas. Um item pode combinar as duas.
- 1.006 itens recuperados ainda têm componentes da referência sem candidatos.
- 6.134 grupos têm relações reconhecidas, mas continuam sem destinos.
- 231 grupos têm spans que já não correspondem ao OCR atual.
- 46 listas com `ibid.` têm sintaxe ainda não interpretada integralmente.

Não houve alterações no catálogo original, no banco canônico ou no OCR. Nenhuma API
foi chamada. Os ganhos medem disponibilidade de candidatos, não precisão editorial,
Recall@K ou validação dos destinos. A auditoria anterior das causas está em
[Diagnóstico dos itens sem destino](../recuperacao/index_destination_gaps_20261106.md).

## Algoritmo e limites de herança

1. Ordenar os grupos por fonte e spans literais, sem depender da ordem dos IDs.
2. Conferir a correspondência do span com os bytes de texto atuais e identificar o
   bloco OCR que contém a referência e seu possível antecedente.
3. Interpretar integralmente a lista: números arábicos, `ibid.`/`ibidem`, qualificadores
   `seq.`/`seqq.`/`sq.`/`sqq.` e intervalos fechados. Não extrair números avulsos de prosa
   ou aplicar essa gramática a pares romano/arábico.
4. Dentro de uma lista, `ibid.` herda o componente imediatamente anterior. Entre grupos,
   registrar a hipótese de antecedente imediatamente anterior no mesmo bloco. Essa
   hipótese pode unir subcláusulas ou verbetes consecutivos; não pressupõe mesmo lema.
5. Interromper a herança automática se houver mudança de bloco/arquivo, referência
   sobreposta, número ou `ibid.` intermediário não representado, marcação XML, possível
   título em linha separada ou distância superior a `--max-gap` (800 caracteres).
   O item continua pesquisável pelo catálogo de origem.
6. Se o antecedente não tem destino, conservar a relação sem procurar um antecedente
   mais antigo. Cadeias `58 → ibid. → ibid.` preservam seus elos e profundidade.
7. Se o antecedente oferece várias referências ou destinos, preservar as alternativas
   com aviso de ambiguidade. A unidade disponível é o grupo: não alegar que o último
   número de uma lista anterior já foi identificado como antecedente exclusivo.

Um bloco OCR não é garantia de coluna ou seção editorial correta. A regra é uma
hipótese local baseada na ordem textual. `ibid_scope_unverified` e as flags da extração
acompanham os candidatos; nenhuma relação constitui certificação.

Uma mudança de hash não bloqueia a recuperação quando o span literal ainda corresponde
ao OCR. Nesse caso há aviso `source_changed_local_span_matches_only`. Isso não certifica
o restante da entrada; spans deslocados ou com conteúdo diferente permanecem pendentes.

## Qualificadores, intervalos e séries editoriais

`125 seqq.` oferece candidatos para a âncora 125, preservando o qualificador. `130–135`
oferece candidatos para o início 130 e preserva o extremo 135. Não se inventam páginas
intermediárias nem se afirma cobertura integral do intervalo. O aviso é
`range_or_continuation_start_only`.

Essa busca numérica usa os cabeçalhos/rodapés já inventariados e mantém a exclusão dos
arquivos selecionados como fontes de índice. O número segue com papel editorial
não confirmado. Grupos vinculados a um perfil especializado não recebem fallback
para cabeçalhos de outra série. Relações de `ibid.` podem reaproveitar candidatos já
produzidos pelo perfil, preservando a incerteza do antecedente.

O localizador ainda não implementa as convenções livro/epístola de PL217, cronologia
de PL027, mudança de tomo, `idem` ou remissões `vide`. Elas exigem regras próprias;
não são equiparadas a `ibid.`. Também não há herança automática entre páginas/colunas.

## Evidências e ranking

O banco `relations.sqlite` usa SQLite/WAL e contém:

- `relations`: texto literal, hashes observado/anterior, spans, tokens, antecedente,
  motivo da relação ou da abstenção, flags e indicação de componentes ainda sem destino.
- `candidates`: ligações por item e arquivo com suporte editorial, alternativas,
  estado navegável e avisos; evidências concorrentes para o mesmo arquivo são preservadas.
- `metadata`: configuração, versão, SHA256 do código e resumo da execução.

A cadeia é percorrida por `antecedent_group_id`. Quando o antecedente é uma referência
original, consultar o grupo correspondente no inventário de entrada; quando foi
recuperado nesta rodada, ele também consta em `relations`. Para herança dentro da
mesma lista, usar `token_index` e `antecedent_token_index`.

Não são transferidos score lexical, snippet nem correspondência de nome do antecedente.
O novo verbete recebe `no_lexical_support`. O score heurístico é 6 para herança e 8
para âncora numérica explícita; não é probabilidade. Se houver múltiplos suportes para
o mesmo arquivo, o primeiro determina esse score e todos ficam registrados. A interface
de consulta preserva os candidatos originais e prefere seu score quando superior.

`all_literal_anchors_have_candidates=true` significa apenas que cada componente
interpretado encontrou alguma alternativa. Não comprova o significado editorial,
a atribuição ao lema ou a extensão completa de uma referência qualificada.

## Conferência visual pontual

Feita pelo assistente nesta rodada, sem revisão humana independente ou amostragem
cega; os destinos físicos não foram certificados por essas conferências.

| Fonte | Observação no fac-símile | Resultado |
| --- | --- | --- |
| [PL058/590](../../../../teste/PL058/images/PL058-590.png), coluna direita | `Victor conf. episc ab Assuris, 100` seguido de `Victor episc. Azurensis, ibid.` | Antecedente reconhecido; o exemplo continua sem destino porque o antecedente não tem arquivo mapeado. |
| [PL079/719](../../../../teste/PL079/images/PL079-719.png), primeira coluna | `Gentiles designant inconvertibiles, 111` seguido da cláusula de Acaronitæ terminada em `ibid.` | Três candidatos herdados da referência 111; grupo `836d67bc74f3a2118276235016f069f5756ba1678f04a1d921eb992cf2ec3ccb`. |
| [PL079/719](../../../../teste/PL079/images/PL079-719.png), primeira coluna | Referência 58 após `Accinctionis nomine...`, seguida de `ibid.` em cláusulas sucessivas | Cadeia preservada; grupos `8ebffec6fd483ed5377d6c965e7c2816b66f4ffb253c59c6ecaeb4146a30ec6c` e `9a361c1503c2e1fbcf24cd05789f820466c08d093b73916430e8a145b6227305`. |

Fontes OCR preservadas:

- [PL058/590](../../../../teste/PL058/text/579c1727-1a17-4068-90d8-79899f0410f0-590.txt).
- [PL079/719](../../../../teste/PL079/text/7974be54-0ac2-4a55-90e7-9ef104707237-719.txt).

O exemplo da cadeia é pesquisável com a grafia atualmente extraída `Accinctiois`;
não foi corrigida silenciosamente para a leitura visual.

## Reexecutar e consultar

Após atualizar os derivados do OCR, apontar o script para o novo catálogo e seu
inventário correspondente. Cada execução exige uma pasta de saída nova.

```bash
python scripts/recover_index_editorial_relations.py \
  --catalog data/index_catalog/search_candidates_002/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --out data/index_catalog/editorial_relations_global_004
```

Para um piloto, acrescentar `--volume PL058 --volume PL079`. O script consulta somente
metadados salvos e fontes de índice relevantes, sem repetir a leitura dos 288 mil OCRs.
O banco complementar evita duplicar o catálogo de aproximadamente 2 GB.

Consulta utilizável com o resultado já gerado:

```bash
python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --relations-db data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --query 'Accinctiois vocabulum' --limit 5 --candidate-limit 20
```

Sem `--relations-db`, a consulta mantém a visão anterior. Com ele, itens recuperados
aparecem como `with_destinations`, mantendo `baseline_state=source_only` e o caminho
do banco de evidências. A opção recusa um banco complementar ligado a outro catálogo.

Artefatos: `summary.json`, `report.md`, `by_volume.csv`, `relations.sqlite`.

## Testes e próximos alvos

```bash
python -m pytest -q tests/test_editorial_relation_recovery.py \
  tests/test_index_destination_gaps.py tests/test_index_candidate_search.py
```

**39 testes passaram.** Incluem cadeias, listas mistas, alternativas, fronteiras,
referências não representadas no intervalo, mudança de OCR, perfis especializados,
preservação das entradas, integração da busca e não transferência de suporte lexical.

O próximo ganho mecânico deve vir dos antecedentes ainda sem mapa e das convenções
explicitadas nas aberturas, além de alinhamento dos spans alterados. Antes de ampliar
a herança entre blocos, convém aproveitar vínculos explícitos de continuidade já
existentes. Embeddings/Jev podem ordenar candidatos atuais sem retirar sua disponibilidade
na busca. A medição de acerto exige uma amostra revisada dos destinos e permanece separada
do aumento de cobertura aqui registrado.

## Reavaliação com estimativas de página e revisão da extração — 2026-11-07

A versão `editorial-relations-v2` aceita `--estimator-candidates`, apontando para o
`candidates.sqlite` do estimador, e `--only-ibid`. O banco complementar deve pertencer
ao mesmo catálogo. São herdadas as alternativas do antecedente imediato e suas
evidências numéricas; isso não transfere confirmação lexical ou certificação.
O adaptador agora preserva a seção da ocorrência atual ao reconstruir grupos.

```bash
python scripts/recover_index_editorial_relations.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --catalog-context --only-ibid \
  --estimator-candidates data/index_catalog/estimated_pages_all_20261107_001/candidates.sqlite \
  --out data/index_catalog/ibid_replay_001
```

Campanha executada: `data/index_catalog/ibid_estimator_20261107_002`.
De 7.433 itens solicitados, 7.429 foram examinados. Foram recuperados candidatos
para **2.831 registros**, contra 1.122 sem o complemento de paginação: ganho de
1.709, sem perda dos anteriores. Esses 2.831 não se sobrepõem aos itens recuperados
diretamente pelo estimador. O suporte adicional a subdivisões e qualificadores
recuperou 16 itens em comparação à versão intermediária, sem perdas.

Quatro itens não foram processados: três ocorrências de PL010 com contexto de tomo
que diverge da representação antiga e uma ocorrência histórica de PG122/773 sem
span atual. Permanecem explícitos em `unprocessed_ibid_item_ids`.

Os intervalos impeditivos foram classificados lexicalmente: 1.980 contêm números
arábicos, 521 romanos ou letras isoladas, 126 outro `ibid.` não representado e 16
uma possível subdivisão deixada fora da referência anterior. Essas categorias
não provam erro de OCR nem de extração. Exemplos que exigem retornar ao parser:

- PL077/742: `Adeodatus servus D. i. 1216.` pode deixar um localizador dentro do
  proprietário; ainda precisa de gramática apropriada.
- PG111/616: `constitutus, b 112.` usa letra antes do número; ainda pendente.
- PG132/699: `..., C. Oculus animi mens, ibid` mostra a letra de subdivisão que
  precisa acompanhar o localizador anterior, evitando uma barreira artificial.
- PG159: `Huniades dimittitur 1448, ibid` pode conter um ano na prosa. Não se deve
  converter todo número intermediário em página nem saltá-lo silenciosamente.

O parser regional `missing-latin-regions-v3` passou a preservar `ibidem` e
subdivisões A–D em listas. O teste negativo `17. A Phoca devictus...` mantém a
preposição na nova cláusula. `ibid. seq.` preserva a indicação de continuação,
sem inventar seu término. A revisão foi feita no OCR e nos scripts; não houve
nova certificação visual dos destinos nesta rodada.

Comparativos e fila: `analysis.json`, `analysis.md`, `pending_relations.csv`,
gerados por `scripts/summarize_index_editorial_relations.py`. A prova de reconstrução
do OCR bruto até um novo catálogo está descrita em
[Regeneração das campanhas](../../../indices/catalogo/index_campaign_regeneration.md).
