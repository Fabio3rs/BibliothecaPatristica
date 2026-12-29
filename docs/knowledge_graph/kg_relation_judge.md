# Juiz cego J2 por questão

A [CLI](../../tools/ocr/cli/kg-relation-judge.cpp) compara duas consolidações E2
sobre a mesma entrada. O [planejador](../../tools/ocr/modules/pdfocr.ocr.kg_relation_judge.cppm)
revalida as respostas e separa as relações inelegíveis. Deduplica os pares
pelo par não ordenado de argumentos e conserva a orientação original para
a comparação local. A avaliação usa o [prompt](../../tools/knowledge_graph/prompts/judge_relations_v1.system.txt)
e o [contrato](../../tools/knowledge_graph/schemas/kg-relation-judge-v1.schema.json).

## Piloto PL010

O dry run dos Fragmenta historica usou 26 relações elegíveis da primeira
inferência e 62 da segunda. A relação r6 da primeira ficou fora porque as
duas posições pertencem à mesma unidade. Vinte pares coincidem, resultando
em 68 pares distintos. As 14 propostas manuais acrescentaram 5 pares.
Os [seis controles](../../tools/knowledge_graph/works/PL010-judge-controls.json)
são hipóteses negativas exploratórias, incluindo pares com assunto próximo.
Podem revelar associações legítimas. Não são um gabarito.

| Medida | Valor |
|---|---:|
| Pares / argumentos distintos / evidências distintas | 79 / 84 / 107 |
| Pedidos agrupados | 25 |
| Entrada se cada par fosse enviado separadamente | 297.291 |
| Entrada agrupada com OCR | 158.809 |
| Economia estimada | 138.482 (46,6%) |
| Entrada agrupada sem os blocos e as listas de contexto | 57.070 |
| Menor e maior pedido com OCR | 3.293 e 11.857 |
| Blocos distintos / ocorrências agrupadas / ocorrências individuais | 112 / 422 / 830 |

Estimativas em o200k_base sobre sistema, conteúdo de usuário e response_format.
A estimativa sem contexto conserva citações, agrupamentos e instruções de J2.
Não mede a saída, o envelope nem descontos do provedor. As 422 ocorrências
contam cada bloco uma vez por pedido. A margem padrão inclui até 500 tokens
de blocos vizinhos inteiros por lado de cada bloco citado, sem cruzar uma
seção do manifesto bibliográfico v2. O bloco central é incluído por inteiro.
O adaptador confere hashes do OCR preparado, cortes UTF-8 e texto literal.

Os grupos privilegiam a questão da inferência revisada. Para pares ausentes
dela, usa-se a questão revisada mais específica em número de argumentos comuns
ao tema, com desempate pela ordem das questões. Sem questão compartilhada,
o grupo segue a questão antiga ou fica em `mixed`. O teto de entrada divide
grupos grandes. Um par que sozinho ultrapassa o teto interrompe o planejamento.

## Reprodução offline

Na raiz, em Bash, use os dois registros completos locais. Os arquivos de
cache e as respostas do provedor ficam fora do Git.

```bash
base=.work/kg_benchmark_v1/PL010-consolidation
out=$(mktemp -d "$base/J2-XXXXXX")
echo "$out"
judge=(./tools/ocr/cli/kg-relation-judge.cpp
  "$base/E2-sol.json" "$base/E2-MkKbWv/result.json"
  .work/kg_benchmark_v1/PL010-scope/bounds.json
  --manual tools/knowledge_graph/works/PL010-consolidation.json
  --controls tools/knowledge_graph/works/PL010-judge-controls.json
  --margin 500 --budget 16000)
"${judge[@]}" --dry-run > "$out/plan.json"
jq '.totals,.excluded' "$out/plan.json"
jq -r '.batches[] | [.batch,.group,.pairs,.input_tokens] | @tsv' "$out/plan.json"
jq '.batches[] | select(.group=="new/q17") | .request.body.messages[1].content | fromjson' "$out/plan.json"
./tools/ocr/tests/kg-relation-judge.cpp
```

Somente `.request.body` vai para o modelo. O usuário da API recebe o texto
dos argumentos originais, speaker, stance, evidências, blocos e pares.
Não recebe as avaliações anteriores, nomes dos grupos, marcadores de controle,
predicados escolhidos ou justificativas. O texto original pode indicar uma
refutação por si mesmo. O cegamento diz respeito à consolidação.

## Uma chamada real opcional

O lote 12 deste plano contém os três pares sobre a duração do reino de Cristo
e 24 blocos de OCR. A entrada estimada é de 4.647 tokens. Confirme o número
no plano caso altere as entradas ou o orçamento. O comando abaixo usa a
credencial do ambiente e pode gerar cobrança. O juiz padrão é GPT-6.2 Sol
com esforço baixo e teto de 16.384 tokens de saída. Usar o mesmo modelo do
extrator mede consistência e pode reproduzir seus vieses.

```bash
"${judge[@]}" --batch 12 --execute --db "$out/judge.db" \
  --stream-dir "$out/streams" > "$out/q17-result.json"
jq '.summary,.batches[].comparisons' "$out/q17-result.json"
```

Sem `--batch`, a execução percorre todos os lotes. Use `--limit 1` para
no máximo uma chamada nova. O cache SQLite reutiliza pedidos idênticos.
Os IDs p1, p2 etc. são locais ao lote. `.totals` descreve o plano completo,
`.selected` descreve a seleção. Use `--batch 12 --validate resposta.json`
para validar offline o JSON de julgamentos do lote.

O validador exige um julgamento por par, IDs de evidência em cada ponta,
blocos de contexto correspondentes e direção compatível com o predicado.
A comparação conta acordo de predicado e direção com cada inferência.
As referências manuais têm vocabulário livre e ficam para leitura lado a lado.
Acordo não comprova a tese. Examine a justificativa, as duas vozes e os
campos de suficiência antes de aceitar qualquer relação. Nenhum vínculo é
publicado ou promovido automaticamente.

## Resultado real do PL010 em 28/12/2026

O histórico local `.work/kg_benchmark_v1/PL010-consolidation/J2-DDNDam`
registra 25 chamadas, incluindo o lote 12 reutilizado no processamento
completo. Foram 155.634 tokens de entrada e 29.691 de saída. O modelo foi
GPT-6.2 Sol com esforço baixo e máximo de 32.384 tokens por chamada.

O relatório original inclui 75 dos 79 pares nas comparações. O lote 6
(run 7) saiu inteiro da contagem porque p4 classificou PARTIALLY_AGREES
com direção not_applicable. Em cópia, a direção foi normalizada para
symmetric pela regra do contrato. A validação offline com o mesmo hash
de pedido aprovou os quatro julgamentos. O resultado derivado está em
`review-6qiUjv/consolidado.json`, com a alteração registrada em
`normalization`. O banco e o resultado original permanecem inalterados.

| Pares | Total | Acordo exato com E2 anterior | Acordo exato com E2 revisada | Só tema |
|---|---:|---:|---:|---:|
| Comuns | 20 | 15 | 17 | 0 |
| Exclusivos da anterior | 6 | 2 | — | 1 |
| Exclusivos da revisada | 42 | — | 16 | 11 |

Dos 62 pares revisados, 33 coincidiram em predicado e direção, 18 receberam
outro vínculo específico e 11 ficaram apenas no mesmo tema. Entre os seis
controles houve quatro NO_RELATION, um SAME_TOPIC_ONLY e um PARTIALLY_AGREES.
Neste último, s2:a22 e s3:a8, o juiz destacou a rejeição comum da origem
do Filho a partir do nada. O controle precisa de revisão.

**Limite do desenho experimental.** E2 conecta posições. J2 agrupa e envia
argumentos. Em 57 das 62 arestas revisadas, pelo menos um argumento tem
múltiplas posições. Isso sinaliza risco de comparar proposições diferentes.
Em r40 a posição p243 expressa a condenação de uma tese e p242 representa
a tese rejeitada. Ambas derivam de s4:a36. O juiz comparou a tese rejeitada
com o anátema de Niceia, enquanto E2 comparou dois anátemas. O próximo
ensaio deve preservar proposição, titular, apresentador e evidências de
cada posição, mantendo ocultos predicado, direção e justificativa. Convém
avaliar oposição lógica e contestação discursiva em campos distintos.

## Avaliação por posição no PL010

A opção `--variant` aceita `j2` (padrão histórico), `j2.1` e `j2.2`.
As duas variantes novas mantêm separados os IDs de posição de cada execução
E2. Duas posições do mesmo argumento podem expressar uma tese e a condenação
dela. O juiz recebe identificadores locais, proposição, titular, apresentador,
modalidade, evidências da posição, argumento e contexto OCR. A origem E2, a
questão, o predicado proposto, sua orientação, as justificativas e as marcas
de controle ficam fora do pedido. A correspondência fica em
`batches[].references[pair_id][].endpoints`. Use `--reverse` para trocar
os lados e testar a sensibilidade à ordem.

Cada posição é avaliada uma vez por lote quanto à fidelidade, titular,
apresentador, modalidade, polaridade, escopo e suficiência documental.
O validador verifica cobertura, direção e pertinência das citações.
O [J2.1](../../tools/knowledge_graph/schemas/kg-relation-judge-v2.1.schema.json)
mantém um único predicado por par.
O [J2.2](../../tools/knowledge_graph/schemas/kg-relation-judge-v2.2.schema.json)
exige uma decisão por dimensão lógica, argumentativa, discursiva, de
atribuição e terminológica. Cada dimensão deve aparecer exatamente uma vez
em `relations`, `none` ou `insufficient`. O último caso exige explicar a
lacuna. Cada vínculo tem escopo, fundamento, direção e evidências dos dois
lados. A soma das contagens de predicados pode exceder a de pares.

Para agrupar os mesmos pares, ambos reservam o maior custo fixo dos dois
contratos. A estimativa usa o custo real de cada contrato. Com margem 500
e orçamento 16.000, os conteúdos de usuário coincidiram nos 30 lotes.

| Variante | Pares | Pedidos | Entrada estimada | q17 | q23 |
|---|---:|---:|---:|---:|---:|
| J2 | 79 | 25 | 158.809 | lote 12 | lote 17 |
| J2.1 | 96 | 30 | 209.126 | lote 11 | lote 16 |
| J2.2 | 96 | 30 | 219.986 | lote 11 | lote 16 |

Há 26 pares antigos e 62 revisados. Para anotar referências manuais e
controles, o planejador procura posições da revisão pelos argumentos e,
se disponíveis, pelas evidências indicadas. Privilegia pares da mesma
questão e aceita apenas uma correspondência única. Das 14 referências,
11 foram associadas e acrescentaram cinco pares. Três dos seis controles
foram associados. Os seis casos ambíguos ficam em `unresolved` com as
alternativas. Em q23, r40 permanece no lote como p243 → p121, mesmo sem
associação inequívoca ao rótulo manual.

### Reprodução

Execute na raiz em Bash. O primeiro bloco só prepara os pedidos.

```bash
base=.work/kg_benchmark_v1/PL010-consolidation
out=$(mktemp -d "$base/positions-XXXXXX")
judge=(./tools/ocr/cli/kg-relation-judge.cpp
  "$base/E2-sol.json" "$base/E2-MkKbWv/result.json"
  .work/kg_benchmark_v1/PL010-scope/bounds.json
  --manual tools/knowledge_graph/works/PL010-consolidation.json
  --controls tools/knowledge_graph/works/PL010-judge-controls.json
  --margin 500 --budget 16000 --model gpt-6.2-sol
  --reasoning low --max-tokens 32384 --timeout 1800)
for v in j2.1 j2.2; do
  "${judge[@]}" --variant "$v" --dry-run > "$out/$v.json"
  jq '.selected, .unresolved' "$out/$v.json"
done
jq -s 'map([.batches[].request.body.messages[1].content]) | .[0] == .[1]' "$out"/j2.{1,2}.json
```

O segundo bloco envia quatro pedidos com cobrança potencial de inferência.
O piloto cobre q17 (reinado de Cristo) e q23 (anátemas). Confira a numeração
no plano se mudar entradas, margem, orçamento ou contratos.

```bash
for v in j2.1 j2.2; do
  for n in 11 16; do
    "${judge[@]}" --variant "$v" --batch "$n" --execute \
      --db "$out/judge.db" --stream-dir "$out/streams" > "$out/$v-$n.json"
    jq '.summary, .batches[].validation' "$out/$v-$n.json"
  done
done
```

Para validação offline use `--variant j2.2 --batch 11 --validate resposta.json`
com o objeto do juiz e sem as opções de execução, banco ou streaming.
A regressão `./tools/ocr/tests/kg-relation-judge.cpp` usa respostas sintéticas.

### Leitura dos resultados

A comparação local traduz CONTRADICTS, EQUIVALENT_TO e PARTIALLY_AGREES
para CONTRADICTORY, EQUIVALENT e PARTIAL_AGREEMENT no J2.2. Os demais nomes
são preservados. `agreement` conta CONFIRMED e CONFIRMED_WITH_ADDITIONS
(outra relação sustentada). PARTIALLY_CONFIRMED sinaliza apoio parcial.
DIRECTION_MISMATCH indica orientação invertida. INVALID_ENDPOINT sinaliza
uma posição sem apoio. UNRESOLVED indica insuficiência para decidir.
RECLASSIFIED indica outro vínculo sustentado. TOPIC_ONLY e UNSUPPORTED
separam afinidade temática de falta de apoio. As referências manuais e os
controles ficam disponíveis para inspeção, sem equivalência automática de
rótulos livres. A concordância mede o julgamento do modelo. Para comparar
versões, inspecione os mesmos IDs de relação de cada origem e os lotes
em revisão antes de interpretar os totais.
