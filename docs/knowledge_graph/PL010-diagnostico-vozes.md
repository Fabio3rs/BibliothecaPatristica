# PL010 — Voz documental e relações no julgamento cruzado

Análise offline dos Fragmenta historica. Os dois E2 receberam os mesmos 153
argumentos. O J2.2 Sol avaliou ambos em 49 lotes válidos, com 169 pares.
Os 62 vínculos da execução Sol revisada estão em `old`, os 101 do Astra em
`new`. Os demais pares são hipóteses manuais ou controles. Os números medem
concordância com um juiz, sem estabelecer a verdade histórica das teses.

| Medida | Sol | Astra |
|---|---:|---:|
| Relações com predicado e direção coincidentes antes de julgar as posições | 36/62 | 60/101 |
| Confirmação integral, incluindo adições | 20 | 34 |
| Confirmação parcial | 13 | 12 |
| INVALID_ENDPOINT | 7 | 30 |
| Posições distintas relacionadas | 98 | 131 |
| Posições com algum campo unsupported | 10 | 14 |

A comparação de predicado segue as três traduções de nomes do J2.2 e respeita
o sentido de relações dirigidas. O classificador atual interrompe a avaliação
da referência assim que algum dos sete campos de uma posição recebe
`unsupported`. Dos 30 casos do Astra, 24 têm exclusivamente essa avaliação
em presentation, cinco apenas em holder, um em ambos. Em 14 dos 24 o juiz
reproduz o predicado e a direção propostos. Essas 14 arestas permanecem em
revisão. A coincidência isolada não autoriza publicação.

Os extratores compartilham 52 pares de argumentos. O Astra acrescentou 42
relações sobre 41 pares exclusivos. Dez foram confirmadas, seis parcialmente
e 16 tiveram posição inválida. As demais receberam outra classificação ou
ficaram sem apoio. A diferença líquida de 39 relações mistura ganhos, perdas
e várias posições por argumento.

## Hipótese testável

O [schema E2](../../tools/knowledge_graph/schemas/kg-consolidation-v1.schema.json)
mistura em presentation a relação entre vozes, a forma de reprodução e o
papel editorial. O [prompt E2](../../tools/knowledge_graph/prompts/consolidation_v1.system.txt)
separa titular de apresentador, mas não fixa o documento que determina
a perspectiva de direct ou reported. O [juiz](../../tools/knowledge_graph/prompts/judge_positions.system.txt)
também não fixa essa perspectiva. Todas as 12 posições Astra com modalidade
rejeitada foram marcadas como reported. Onze vieram de argumentos com
stance reported. No Sol, nove das dez rejeições de modalidade são quotation.

- Em s1:a33, p38 e p97 do Astra usam a mesma evidência s1:e23. A primeira
  pessoa de «pronuntiamus» indica uma declaração do sínodo. A obra pode
  reproduzir a sentença e o resumo português pode usar terceira pessoa.
  Essas posições participam de nove relações distintas no relatório.
- Em s4:a36, p187 associa o titular anon ao ato de condenar. O texto distingue
  a voz que profere o anátema dos opositores a quem a tese é atribuída. Em
  r64 o juiz identifica convergência entre condenações. Trocar apenas a
  modalidade deixaria o problema de titular e o predicado sem correção.
- Em r28, o J2.2 identifica uma contestação de atribuição e descreve duas
  atribuições incompatíveis. O contrato permite só uma decisão por dimensão.
  Registrar a contestação pode ocultar a coincidência no conflito.

## Ensaio proposto, sem alterar contratos históricos

1. Fixar o ponto de vista no documento imediatamente citado. Definir direct
   como ato da voz local, reported como relato por essa voz de posição alheia,
   quotation como reprodução textual identificável de outra fala nesse
   documento, editorial como intervenção editorial e uncertain como falta de
   base. A forma gramatical da paráfrase em português não decide a modalidade.
   Fornecer a mesma regra ao extrator e ao juiz. Não copiar stance.
2. Testar primeiro apenas a mudança de instruções, com o mesmo schema.
   Reavaliar as posições congeladas com ambos os juízes para medir mudança
   de critério. Depois manter o juiz fixo e variar a extração. Incluir
   exemplos aceitos, recusados e casos sem contexto. Usar os localizadores
   originais para parear execuções e manter uma amostra de outra obra.
3. Caso persista ambiguidade, substituir presentation por campos independentes.
   Usar document_id fornecido no contexto, voice (own, attributed, unknown),
   act (assert, deny, condemn, interpret, other, unknown) e, quando houver base,
   forma de reprodução (verbatim, paraphrase, unknown) em relação à fonte
   interna. Guardar o vínculo editorial em metadados do documento. Definir
   holder_id como responsável pelo ato atual e presenter_id como a voz que
   o apresenta. Usar null quando a identidade não estiver demonstrada.
4. Representar uma tese atribuída e sua condenação por posições distintas.
   Um campo opcional target_position_id no ato pode apontar para a tese
   dentro do mesmo argumento. Validar referências, evidências e ausência de
   ciclos. Preservar a restrição entre seções das relações comparativas E2.
   Manter a tese atribuída sem presumir adesão real da pessoa acusada.
5. Preservar os estados originais de validação. Reportar em paralelo
   coincidência de predicado, direção, campos de posição questionados e
   suficiência documental. Separar conflito de atribuições de contestação
   dirigida. Avaliar se REFUTES implica OBJECTS_TO em uma métrica hierárquica
   adicional, preservando a contagem exata.

Os TSV locais em `.work/kg_benchmark_v1/PL010-consolidation/sol-vs-astra-yjhQfI/`
detalham as 163 relações e as 24 posições com campos recusados em
`diagnostico-j22.tsv` e `posicoes-revisao.tsv`. Os IDs de posição e relação
só são únicos dentro do respectivo extrator.

## Primeiro ensaio implementado

A [regra compartilhada](../../tools/knowledge_graph/prompts/document_voice_v1.system.txt)
fixa a perspectiva no documento local. J2.3 acrescenta a regra ao prompt de
J2.2 e mantém o JSON de resposta `kg-relation-judge-v2.2`. E2.1 acrescenta
a mesma regra à consolidação com `--document-voice` e mantém
`kg-consolidation-v1`. Os modos antigos continuam disponíveis. O diagnóstico
planejado como J2.4 é uma comparação local adicional nos modos por posição.
Não requer outra chamada ao modelo.

### Reprodução no PL010

Execute da raiz do projeto em Bash. O relatório de referência deve ser o
J2.2 completo, obtido com os mesmos registros, opções, controles e modelo.
A CLI verifica o hash de cada pedido J2.2 reconstruído e suas referências,
depois revalida as respostas históricas. No piloto, a reconstrução remove
somente a instrução adicional. Se houver diferenças no modelo, nos dados ou
na divisão dos lotes, a execução é interrompida antes do envio.

```bash
base=.work/kg_benchmark_v1/PL010-consolidation
prior="$base/sol-vs-astra-yjhQfI/j2.2-sol.json"
out=$(mktemp -d "$base/voice-XXXXXX")
judge=(./tools/ocr/cli/kg-relation-judge.cpp
  "$base/E2-MkKbWv/result.json" "$base/E2-astra-0XsvI2/result.json"
  .work/kg_benchmark_v1/PL010-scope/bounds.json
  --manual tools/knowledge_graph/works/PL010-consolidation.json
  --controls tools/knowledge_graph/works/PL010-judge-controls.json
  --margin 500 --budget 16000 --model gpt-6.2-sol
  --reasoning low --max-tokens 32384 --timeout 1800)
"${judge[@]}" --variant j2.2 --replay "$prior" > "$out/replay.json"
pilot=("${judge[@]}" --variant j2.3 --voice-pilot "$prior")
"${pilot[@]}" --dry-run > "$out/pilot.json"
jq '.selected,.baseline_positions' "$out/pilot.json"
```

O piloto preserva os lotes completos que contêm ao menos uma posição com
campo unsupported. A seleção é local. Nenhum resultado anterior é enviado.
O plano completo permanece em `totals` e o custo do recorte em `selected`.
No PL010 são 14 lotes, 68 pares e 124.380 tokens de entrada. As 88 avaliações
de posição incluem 24 recusadas, 56 controles e 8 intermediárias. A unidade
de contagem é a posição dentro do lote. Controles são posições antes aceitas,
sem qualquer campo parcial ou insuficiente. Não equivalem a gabarito humano
nem aos pares de controle de `--controls`. O recorte é intencionalmente
enriquecido com falhas e não estima a taxa global de acerto.

Para executar o piloto pago após o bloco anterior, use o mesmo diretório
nas retomadas. A opção `--limit 1` permite começar com uma chamada nova.

```bash
"${pilot[@]}" --db "$out/judge.db" --stream-dir "$out/streams" \
  --execute > "$out/result.json"
jq '.diagnostics,.position_changes,[.batches[]|select(.status!="valid")|.batch]' "$out/result.json"
```

Os contadores `rejected_to_control` e `control_to_rejected` registram mudanças
nas duas direções. Inspecione também as transições para `uncertain` e os
campos em `position_changes`. Apenas lotes válidos entram nas transições.
Cruze batch e position_id com `references[].endpoints` de cada par para
voltar ao ID de origem. Em `comparisons[].references[].assessment`,
direction_match nulo indica ausência do predicado esperado. Um vínculo
simétrico com predicado coincidente satisfaz a direção. Os contadores
`*_predicate_direction_match` independem do apoio documental. O aceite
estrito continua em `summary`. Um resultado diferente em uma inferência
isolada pode também refletir variação do modelo.

### Consolidação E2.1

Execute o dry run abaixo separadamente. Para inferência paga troque
`--dry-run` por `--execute --db "$out/e21.db" --stream-log "$out/e21.jsonl"`
e redirecione para um novo arquivo. A estimativa no PL010 é 37.133 tokens
de entrada. A comparação de novas extrações deve usar evidências originais
e argumentos, pois os IDs das posições são locais a cada execução.

```bash
./tools/ocr/cli/kg-consolidation.cpp "$base/graph.json" --document-voice \
  --model gpt-6.3-astra --reasoning low --max-tokens 128000 \
  --timeout 1800 --stream --dry-run > "$out/e21.json"
```
