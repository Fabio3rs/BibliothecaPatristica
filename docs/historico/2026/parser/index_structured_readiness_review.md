# Estatísticas de estruturação dos índices para busca e navegação

Revisão de 2026-11-05. Objetivo: representar o conteúdo editorial em registros
pesquisáveis, preservando hierarquia, texto, referência literal e origem, para
depois oferecer navegação até os destinos. A mera quantidade de candidatos ou
de caracteres consumidos não mede a conclusão desse objetivo.

Dados da conferência em
`data/index_entry_parser/structured_readiness_review_001/stats.json`.
Os três bancos experimentais consultados foram abertos com `mode=ro` e
`query_only=ON`. Nenhuma alteração de banco, OCR, parser ou site nesta revisão.

## Escopos que não devem ser somados

| Etapa / snapshot | Escopo | Resultado | Significado |
|---|---|---|---|
| Descoberta regional v2 | 407 volumes/partes; 288.278 arquivos | 2.586 regiões candidatas | Inventário de estruturas; não extração integral de verbetes |
| Parser sobre páginas descobertas | 2.205 páginas | 214.498 unidades candidatas | Registros experimentais; 1.740 páginas com candidatos e 465 sem candidatos |
| Parser sobre páginas cadastradas, `all_registered_002` | 1.101 páginas | 44.116 unidades candidatas | Snapshot separado, com quatro erros históricos; não somar ao anterior como total único |
| Recuperação regional, `orphan_recovery_all_004` | 53 volumes; 256 páginas iniciais | 28.466 unidades com associação regional proposta | Reassociação de unidades existentes; não novas extrações |
| Localização mecânica, quatro perfis | PL010, PG069, PG110, PO022 | 1.709 ocorrências interpretadas; 992 com 1–4 arquivos candidatos | Candidatos a destino; não links confirmados |
| Resumos/catálogos de sermões | 6 páginas de quatro volumes | 179 registros, com 307 itens numerados | 79 resumos e 100 registros de catálogo/resumo ainda não separados |

O total antigo de 3.249 regiões foi substituído por 2.586 na execução integral
v2. As reextrações locais posteriores não foram incorporadas numa execução única
dos 214.498 candidatos. Não existe nesta auditoria um total global deduplicado de
verbetes atuais, nem uma porcentagem de conclusão do corpus.

Na recuperação regional, 86 regiões e 65 aberturas desconhecidas pertencem ao
snapshot original. PL218/PL219 receberam depois uma revisão local: suas 23
regiões foram reunidas em três, com uma abertura ainda desconhecida. Esses
números não devem ser apresentados como uma nova execução integral já feita.

## Estado mais recente das 23 páginas trabalhadas

Foi feita uma composição explícita por arquivo, substituindo versões antigas:

- baseline `paragraph_rows.sqlite`, run `e1a75d752efa4088a7b649c87e839f7a`;
- PL217: run `d4f73e3ce8524c6eac4c20067e5ebb0a`;
- PG046/635: run `e13e934eaec94a68849fa77047dc6bc4`;
- PG046/637: snapshot JSON posterior à correção humana de `optima`.

Não é um novo banco consolidado. Em particular, a substituição de 637 vem de
JSON; somar todas as linhas dos bancos históricos produziria duplicações.

| Medida | PG046 | PL217 | Total |
|---|---:|---:|---:|
| Páginas físicas | 10 | 13 | 23 |
| Unidades textuais candidatas | 769 | 3.011 | 3.780 |
| Grupos literais de referências | 1.468 | 3.011 | 4.479 |
| Unidades com vários grupos de referências | 222 | 0 | 222 |
| Registros de resíduo | 17 | 22 | 39 |

Todos os 23 hashes de fonte conferem com os arquivos atuais. As 3.780 unidades
conferem literalmente com seus spans; os 4.479 grupos também conferem, incluindo
o texto proprietário de cada grupo. Isso prova rastreabilidade ao OCR atual,
não fidelidade visual, atribuição editorial ou completude da extração.

Há 3.603 unidades com segmentação candidata, 99 grupos de parágrafo com limites
impressos pendentes e 78 grupos delimitados por revisão visual dirigida. Onze
junções locais de PL217 têm revisão visual de atribuição e leitura. Esses estados
pertencem a camadas diferentes e não devem ser somados como aprovações.

Todas as 3.780 unidades registram mapeamento de edição e destino ainda não
tentados. Isso se refere a esta amostra, não às resoluções de outros experimentos
ou do banco principal. Os campos de qualidade ainda não estão completos em
todas as versões: ausência de um campo não significa aprovação.

## Correção da leitura das estatísticas de PG046/635

Há 96 unidades: 78 grupos delimitados visualmente e 18 grupos de parágrafo.
Dezenove unidades possuem vários grupos de referências; duas carregam alerta
de continuação inicial. Portanto, não são 96 verbetes autônomos certificados.

Os 136 grupos de referências não são 136 destinos nem necessariamente 136
ocorrências materiais: um grupo pode conter lista, intervalo ou `ibid.`.

O consumo de texto candidato passou de 3.694 para 5.211 caracteres não brancos,
num denominador de 5.800 caracteres classificados como candidato ou resíduo:
63,7% para 89,8%. Esse denominador **exclui 2.915 caracteres classificados como
material editorial candidato**, inclusive blocos OCR problemáticos. Não é 89,8%
de precisão, recall ou completude visual da página. Os três resíduos também não
equivalem a três verbetes faltantes: um deles contém o grupo extenso de Psalmi.

## O que falta entre os registros atuais e um índice útil

O SQLite atual já conserva uma linha por candidato, mas os dados ficam em
`candidates.entry_json`; os grupos internos estão aninhados. Isso é staging
estruturado, ainda não uma camada de consulta/exportação consolidada para o site.

Exemplo real: o grupo de Oculi preserva cláusulas como `Oculi distorti quid`,
`Oculi columbæ quid mystice` e `Oculorum pulchritudo quæ`, cada uma com seu
localizador literal. `text_display` contém apenas a primeira cláusula. Indexar
somente esse campo deixaria parte do conteúdo sem busca. Indexar o texto completo
permite encontrá-lo, mas a apresentação ainda precisa mostrar a cláusula correta,
seu contexto e sua referência, sem converter cada cláusula num lema independente.

Há também limites locais a conferir: em Oculi, um grupo foi recortado como
`1058; et`, deixando `cur sicut columbæ` na cláusula seguinte. Preservação literal
e spans válidos não bastam para certificar a separação entre texto e referência.

Uma representação de consulta deve distinguir:

1. Seção editorial, seu tipo, título, ordem e convenções numéricas.
2. Unidade textual e suas cláusulas/subentradas, com relação de contexto explícita.
3. Grupos de referências literais e, quando interpretadas, ocorrências individuais.
4. Fragmentos de origem: uma unidade pode usar várias colunas ou páginas.
5. Destinos candidatos e confirmados, com seus estados e evidências separados.

O nome de busca pode ser normalizado sem substituir a grafia original. O texto
de busca deve incluir as cláusulas pertinentes. A exibição precisa preservar o
texto legível, o contexto disponível, a citação impressa e o acesso à página do
índice. Continuações incompletas devem permanecer sinalizadas.

Um registro com texto e contexto suficientemente revisados pode ser pesquisável
e levar à página **de origem do índice** antes de ter o destino resolvido. A
referência ao destino permanece literal e marcada como pendente. Assim, a etapa
de localização não impede todo aproveitamento do conteúdo já estruturado.

## Indicadores e próximo trabalho

Passar a reportar separadamente: unidades literais rastreáveis; cláusulas
representadas; unidades completas/contextualizadas; referências literais;
ocorrências interpretadas; links de origem disponíveis; destinos candidatos;
destinos confirmados; e registros aptos à apresentação conforme contrato definido.

Atualmente a quantidade apta à publicação é **não medida**, não zero presumido
nem 3.780 por presença de texto. Resíduos devem ser medidos também em caracteres
e números, e unidades sem contexto não devem ser descartadas do armazenamento.

Prioridade proposta: consolidar uma versão por ocorrência de origem em banco
experimental; expor unidades, cláusulas, referências e fontes em tabelas/views
consultáveis; montar um export de amostra que mostre exatamente o texto que será
pesquisado e exibido. Conferir essa amostra antes de generalizar. Em paralelo,
continuar reparos de fragmentos e referências com base no material preservado.
Esse export ainda não foi implementado nesta revisão.

Atualização posterior: a consolidação relacional, busca local e export de amostra
foram implementados e executados nas 23 páginas. Ver
[Consolidação e busca experimental](structured_index_experiment.md), com os
comandos e limites do resultado. A contagem apta à publicação continua não medida.
