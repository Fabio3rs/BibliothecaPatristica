# PL010 — referências bíblicas e suporte de relações

> Estudo anterior à implementação. Consulte a [política v2 e os comandos atuais](kg_scripture_cpp.md) para reproduzir a auditoria por extremidade. Os resultados abaixo documentam a política v1.

Investigação offline de Hilário e Auxêncio nas páginas físicas 309–313.
O [relatório em JSON](PL010-support.json) contém os IDs locais dos bancos,
as oito referências do pedido, as distâncias em bytes UTF-8 e os sete lados
de relações que pedem revisão. A fonte foi o registro GPT-5.4 com
`--reconcile` e as 139 âncoras localizadas. Os ensaios usaram cópias
temporárias. O índice original e os bancos permaneceram intactos.

## Três verificações diferentes

1. Encontrar o marcador no OCR. Os oito têm ocorrência única no recorte
   indicado. Nenhuma das oito listas de evidências fornecidas pelo modelo
   continha o marcador completo.
2. Identificar a passagem bíblica. Convém guardar separadamente a grafia do
   OCR, a leitura da edição e o candidato canônico. Dois índices derivados
   do mesmo OCR podem repetir o mesmo erro.
3. Demonstrar o uso da passagem por um argumento. A distância entre a
   referência e o argumento ajuda a ordenar os casos para revisão.
   Sozinha ela não demonstra citação, interpretação ou alusão.

O [validador de entradas](../../tools/ocr/modules/pdfocr.ocr.kg_index.cppm#L277)
interrompe uma entrada na primeira falha. A29 cita R6 e R7. Acrescentar só
R6 em uma cópia fez surgir o erro de R7. Acrescentar os oito marcadores em
`extra_evidence` e vincular cada ID à referência correspondente reduziu os
erros exibidos de 13 para 6. O ensaio prova que o consumidor pode localizar
os marcadores a partir do pedido. Não valida o conteúdo das associações.

## Cruzamento dos bancos

As oito linhas coincidiram por volume, página e texto exato com uma
ocorrência em `scripture_citations.db` e uma menção em
`summary_scripture_citations_v3.db`. As oito menções têm origem `ocr`.
As duas bases também registram `num. 6` e `num. 9` nas páginas 309 e
311 como Números. Pelo contexto parecem remissões a parágrafos. Não fazem
parte do pedido de oito referências. O índice alfabético tem 318 verbetes
de PL010 e nenhuma linha de `alphabetical_scripture_refs` vinculada aos
IDs desse volume. O texto de comparação veio de `canonical_bibles.db`,
versão `VulgClementine`.

| Marcador | Argumento | Referência segundo o OCR | Observação |
|---|---|---|---|
| R1 | A03 | 1Jo 2,18 | E05 contém a proposição sobre muitos anticristos. O marcador está 53 bytes adiante. |
| R2 | A01 | Jo 20,19 | E02 trata da paz. A remissão vem depois da menção aos apóstolos. |
| R3 | A09 | 2Cor 11,14 | O marcador está em b7 e E22 em b11. O fac-símile mostra continuação entre colunas. |
| R4 | A12 | Jo 10,30 | O marcador vem antes da leitura discutida em E28 e E29. |
| R5 | A16 | Ex 7,1 | A frase sobre Moisés e o faraó está em E70. E71 trata de Israel e do primogênito. |
| R6 | A29 | Jo 16,5 | A imagem e o texto latino apontam para Jo 17,3. |
| R7 | A29 | Mt 28,19 | O marcador vem após a fórmula batismal. E103 termina 295 bytes antes dele. Verificar o escopo de A29. |
| R8 | A30 | 1Cor 8,6 | O marcador fecha a fórmula sobre Pai e Senhor. E106 contém a primeira parte. |

Em R3, o OCR preparado juntou `minis-` a `nionem` do aparato. Na
[imagem da página 310](../../teste/PL010/images/PL010-310.png), a continuação
do texto principal está no topo da coluna direita, em `tris in lucis...`.
A evidência mais próxima do marcador no mesmo recorte é E17, usada em A24
sobre o amor às paredes. Uma regra de vizinhança simples trocaria o assunto.

Na [página 312](../../teste/PL010/images/PL010-312.png), coluna impressa 616,
o fac-símile confirma `Esai. I, 2` após a frase sobre Israel. Esse nono
marcador está em p312:b15, intervalo [210,220), ausente dos dois bancos
de citações e do pedido. O catálogo em `tools/scripture/book_catalog.py`
tem `esaias`, mas falta testar a abreviação `esai`. Is 1,2 fala de filhos
criados e exaltados. A frase de E71 se aproxima de Ex 4,22, que menciona
Israel como primogênito. Conservar a leitura impressa e marcar o paralelo
para revisão. Não substituir uma referência pela outra.

Na [página 313](../../teste/PL010/images/PL010-313.png), coluna impressa 618,
a leitura visual de R6 é `Joan. XVII, 3` na terceira linha. O OCR preservado
diz `Joan. xvI, 5`. A Vulgata em Jo 17,3 começa por *Hæc est autem vita
æterna* e contém *et quem misisti Jesum Christum*. Jo 16,5 e 17,5 divergem.
O [estudo de fronteiras](kg_boundaries_cpp.md) já havia sugerido Jo 17,3.
Uma releitura automática do recorte com três perfis variou entre 3 e 5.
A proposta de correção combina inspeção visual e comparação textual.

## Relações dirigidas

Em cada lado comparei os segmentos reconciliados somente com as evidências
do argumento daquele lado, exigindo bloco e intervalo sobrepostos. O modelo
forneceu 25 relações. Há 43 de 50 lados sobrepostos e 18 de 25 relações
com sobreposição nos dois lados. Os sete casos representam cinco trechos
distintos.

| Relações | Lado a rever | Evidência mais próxima | Distância |
|---|---|---|---:|
| A03 → A02, A04 → A03, A34 → A03 | A03 | E06 | 1 byte |
| A05 → A06 | A05 | E09 | 2 bytes |
| A18 → A17 | A18 | E67 | 51 bytes |
| A29 → A27 | A27 | E94 | 25 bytes |
| A33 → A19 | A33 | E60 | 44 bytes |

A [projeção para v1](../../tools/ocr/modules/pdfocr.ocr.kg_index_v2.cppm)
reúne os IDs das duas pontas. O [teste de vínculo](../../tools/ocr/modules/pdfocr.ocr.kg_index.cppm#L304)
permite que E66, usada por A17 e A18, satisfaça ambas. Por isso A18 → A17
aparece no aviso por lado, mas não entre os seis erros. A frase de A18
expõe precisamente a contestação. Preservar a evidência nova e revisar sua
atribuição é mais informativo que descartá-la pela ausência de sobreposição.

Para A03 a mesma frase sobre negar Cristo tal como pregado pelos apóstolos
precede E06. A05 fala da dignidade palaciana imediatamente antes de E09.
A27 apresenta a defesa contra acusadores antes de E94. A33 contém uma
condicional que a âncora encerra em *si vero aliud*. Neste último caso
é preciso verificar também a continuação da frase. A proximidade de 51
bytes faria todas as 25 relações passarem no teste geométrico desta obra.
Não há base para usar esse número como limiar de aceitação.

## Próximo ensaio recomendado

- Resolver os marcadores uma vez por obra pelo ID local e pelo texto exato.
  Manter evidências de uso separadas dos intervalos dos marcadores.
- Emitir erros por referência e por lado da relação. Agrupar revisões pelo
  argumento e intervalo, preservando a lista de vínculos afetados.
- Testar o alias `Esai.` com positivos e negativos e registrar em separado
  a leitura do fac-símile. Recalcular os intervalos no OCR preparado.
  Os offsets dos bancos de citações usam outra representação.
- Usar R3, R5 e R7 como controles contra a seleção automática da frase mais
  próxima. Usar A18 → A17 contra o reaproveitamento indevido de E66.

## Reproduzir o ensaio dos marcadores

Na raiz, em Bash, com os arquivos do piloto. O filtro abaixo só gera uma
cópia experimental. O validador exige ocorrência única para a evidência
nova. O código de saída esperado continua sendo 1 pelos vínculos pendentes.

```bash
dir=$(mktemp -d)
jq '(.request.body.messages[1].content|fromjson|.reference_candidates|INDEX(.id)) as $r |
    .result.index |
    ([.entries[].references[].reference_id]|unique) as $ids |
    .extra_evidence += [$ids[] as $id |
      {id:("marker_"+$id),locator:$r[$id].locator,quote:$r[$id].raw}] |
    (.entries[].references[]) |= (.evidence_ids += ["marker_"+.reference_id])' \
    arquivo-morfologia.json > "$dir/markers.json"
./tools/ocr/cli/kg-index-v2.cpp /tmp/kg-playground.db --run 2 \
    --boundaries /tmp/PL010-bounds.json --reconcile \
    --validate "$dir/markers.json" > "$dir/check.json" || test $? = 1
jq '.reconciliation.errors' "$dir/check.json"
```
