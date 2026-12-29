# Recuperação no meio da janela e tamanho das unidades de extração

Pesquisa de 26 de dezembro de 2026. A pergunta do piloto é se a posição de uma
passagem afeta a recuperação de argumentos, vozes e citações literais.

## Evidência disponível

As fichas de [GPT‑6.2 Sol](https://developers.openai.com/api/docs/models/gpt-6.2-sol),
[GPT‑6.2 Astra](https://developers.openai.com/api/docs/models/gpt-6.2-astra)
e [GPT‑6.3 Astra](https://developers.openai.com/api/docs/models/gpt-6.3-astra)
informam janela de 1.050.000 tokens e saída máxima de 128.000. Acima de 272.000
tokens de entrada há tarifa de contexto longo sobre o pedido inteiro.

No [AA-LCR analisado pelo Kaggle](https://www.kaggle.com/blog/aa-lcr-the-difference-in-long-context-reasoning-is-cost/),
100 perguntas usaram aproximadamente 100 mil tokens de documentos por pedido,
sem busca ou turnos adicionais. Na tabela de dezembro, GPT‑6.2 Sol marcou 85,7%,
GPT‑6.3 Astra 84,7% e GPT‑6.2 Astra 81,7%. Após revisão das respostas de referência,
o 6.3 Astra liderou o subconjunto de 77 questões claras com 98,3%. O resultado
é sensível ao gabarito. A dificuldade residual envolveu dados esparsos em
documentos pouco padronizados. Não há separação por posição nessa tabela.

O [MLCR-AA](https://artificialanalysis.ai/evaluations/mlcr-aa) distingue
correção, completude e aprovação conjunta em documentos sintéticos de 25–64 mil
tokens. GPT‑6.2 Sol e GPT‑6.3 Astra, ambos em esforço máximo, tiveram 98,9% e
97,2% na métrica de correção. A melhor completude de todo o painel foi 64,8%.
As métricas usam critérios diferentes. Esses valores não estimam a cobertura
dos argumentos no OCR.

[Lost in the Middle](https://arxiv.org/abs/2307.03172) documentou vantagens
nas extremidades da entrada. O estudo de [falhas posicionais de 2026](https://arxiv.org/abs/2605.23170)
variou tamanho, posição e material circundante. A sensibilidade mudou conforme
o modelo e a semelhança dos distratores. Não avaliou GPT‑6.2 ou GPT‑6.3.
[NoLiMa](https://arxiv.org/abs/2502.05167) aborda a recuperação com pouca
sobreposição lexical. [RULER](https://arxiv.org/abs/2404.06654) inclui
múltiplos alvos e agregação. Para os modelos atuais não localizei resultados
públicos controlados suficientes para fixar uma perda percentual no centro.

## Perfil de planejamento

Os padrões de kg-volume, kg-boundaries-v2 e kg-mix reservam 128.000 de saída
em uma janela conservadora de 1.000.000. A margem de 4.096 deixa 867.904 para
os blocos estimados na v2 ou para as mensagens medidas no kg-mix. Use
`--context 1050000` para explorar a capacidade integral declarada.
O limite de saída do kg-work continua explícito nos exemplos. Use
`--max-tokens 128000` para reproduzir o perfil. A contagem local usa o200k_base.

No PL010 com resumos 22, os 13 candidatos cabem em uma chamada por obra.
Os dois rascunhos bloqueados também caberiam, mas continuam pendentes. O maior,
De Trinitate, tem aproximadamente 283.582 tokens de blocos e 12 livros de
13.746 a 40.949 tokens. A divisão pelos livros evita a faixa de preço de
contexto longo e permite acompanhar a cobertura de cada livro.

## Piloto posicional

Reproduza o [experimento de misturas](kg_mix_cpp.md). Para manter a obra
inteira e trocar apenas o alvo, execute a partir da mesma pasta temporária.

```bash
jq -e '.strategies.whole_context.calls[0].manifest' "$dir/mix.json" > "$dir/integral.json"
./tools/ocr/cli/kg-work.cpp "$dir/integral.json" --section s4 \
    --model gpt-5.4 --max-tokens 128000 --dry-run > "$dir/alvo-s4.json"
```

Os 15 pedidos locais por alvo compartilharam o prefixo até o campo target.
Cada um teve 67.850 tokens de mensagens. A soma bruta foi 1.017.750, antes de
qualquer benefício de cache. O grupo de seções pequenas consumiu 77.102 tokens
em nove pedidos e a extração integral com pistas, 67.849 em um pedido.
Nenhuma resposta de modelo foi produzida.

O centro é relativo à entrada efetivamente enviada. Na versão integral com
pistas, a posição de 50% está em PL010:p343:b7@0. O fim do decreto do fragmento
III e a abertura da carta de Libério do IV dividem o bloco no byte 1461.
A seção IV começa perto de 50,6%. Testar o titular, destinatário, relação e
uma citação de cada lado da fronteira. Não usar como gabarito somente as
citações já repetidas nas pistas, que aparecem perto do fim do pedido.

1. Montar um conjunto revisado de passagens independentes em latim, com
   afirmações explícitas, negações, remissões indiretas e documentos citados.
2. Manter o trecho e a pergunta fixos. Variar a posição para 10%, 25%, 50%,
   75% e 90% dos tokens da entrada. Rodar primeiro sem pistas. Variar a ordem
   apenas em cópias de avaliação com documentos independentes, preservando a
   ordem interna, o contexto imediato e os localizadores. O manifesto original
   exige ordem física. O controle literal abaixo usa um montador separado.
3. Comparar 8, 16, 32 e 64 mil tokens. Usar obras maiores para 128 e 256 mil.
   Repetir com pistas e medir separadamente a execução natural em ordem editorial.
4. Medir a proporção de itens esperados recuperados, atribuições invertidas,
   citações literais válidas, relações entre seções e truncamento. Calcular a
   diferença em pontos percentuais entre a média das extremidades e o centro
   nos mesmos itens, com intervalo de confiança pareado por documento.
5. Começar com alvos de 8–16 mil tokens e até 32 mil de leitura quando for
   preciso contexto adicional. Preservar seções naturais e comparar contra
   a obra integral. Escolher o maior tamanho que mantenha cobertura e atribuição
   aceitáveis no centro. Essas faixas são hipóteses para o piloto.

## Primeiro controle sem gabarito humano

O [roteiro de revisão](kg_pl010_revisao_posicional.md) tem seis trechos
pendentes. O teste automático usa as mesmas fontes para outra tarefa. Dada
uma expressão única, o modelo deve localizar o ID e copiar os cinco itens
seguintes separados por espaço, preservando pontuação e grafia. O programa
relê o OCR, valida o manifesto, calcula os offsets em bytes no bloco preparado
e rejeita pistas ausentes, repetidas ou sem continuação suficiente. As pistas
foram escolhidas para o piloto em [PL010-position.json](../../tools/knowledge_graph/works/PL010-position.json).

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-boundaries-v2.cpp --volume PL010 --run 22 > "$dir/v2.json"
./tools/ocr/cli/kg-position.cpp "$dir/v2.json" > "$dir/position.json"
jq '.review' "$dir/position.json" > "$dir/review.json"
jq '.references' "$dir/position.json" > "$dir/references.json"
jq -c '.trials[] | select((.probe==2 or .probe==3)
    and (.window==8000 or .window==32000)
    and (.target_percent==10 or .target_percent==50 or .target_percent==90))
    | {id,messages}' "$dir/position.json" > "$dir/PL010-smoke.jsonl"
```

Envie ao modelo somente o conteúdo de `messages` de cada caso em uma chamada
independente. Guarde o ID localmente. A CLI não faz chamadas externas.
O arquivo de respostas deve ser um objeto JSON indexado por ID de teste.
Cada valor é a resposta decodificada com `locator` e `quote`. A pontuação
aceita subconjuntos, rejeita IDs desconhecidos e só normaliza espaços na citação.

```bash
./tools/ocr/cli/kg-position.cpp "$dir/v2.json" --answers "$dir/answers.json" > "$dir/scores.json"
jq '.scores | group_by([.window,.target_percent]) | map({
    window:.[0].window, target:.[0].target_percent, n:length,
    correct:(map(select(.score.both))|length)})' "$dir/scores.json"
```

Com seis pistas, quatro tamanhos e cinco posições são 120 pedidos potenciais,
3.544.785 tokens de mensagens em o200k_base. O subconjunto de 12 usa 239.868.
A faixa nominal de 64 mil ficou em 62.178–62.188 tokens por disponibilidade de
texto. O desvio máximo do alvo foi 1,70 ponto percentual. Os 24 casos centrais
ficaram entre 48,49% e 51,58% da entrada. As posições usam contagem do prefixo
até o começo da pista no OCR, sem o envelope do provedor.

Em cada combinação de pista e tamanho, os cinco casos têm os mesmos blocos
de fundo na mesma ordem cíclica. Apenas o bloco alvo muda de lugar. Trechos
de um mesmo bloco físico ficam juntos. A reorganização é artificial e não
altera a ordem no corpus. Os testes com respostas simuladas exercitam o
avaliador. Não medem qualidade de modelo. Uma falha pode envolver localização
ou transcrição e os dois resultados são registrados separadamente. Mesmo
acerto integral não demonstra cobertura dos argumentos. Para avaliar o KG,
use textos em ordem editorial e uma revisão independente. As seis pistas,
duas no mesmo bloco, são uma amostra exploratória.

## Execução em C++23 com GPT‑6.2 Sol

O executor [kg-position-run.cpp](../../tools/ocr/cli/kg-position-run.cpp) lê o
plano JSON completo. A preparação usa o [tokenizador C++ local](kg_volume_cpp.md). O executor e
o avaliador funcionam em C++ sem carregar Python ou retokenizar o OCR.
O plano local do PL010 já está em `.work/kg_benchmark_v1/PL010-position/plan.json`.
Para reproduzir em outra máquina, use o `position.json` gerado acima.

```bash
dir=.work/kg_benchmark_v1/PL010-position
runner=./tools/ocr/cli/kg-position-run.cpp
"$runner" "$dir/plan.json" --dry-run
"$runner" "$dir/plan.json" --suite full --dry-run
```

A seleção padrão é `smoke`, com 12 casos das pistas 2 e 3 em 8 e 32 mil
tokens, a 10%, 50% e 90%. As pistas estão no mesmo bloco físico e não
são amostras independentes. Use `--suite full` para as seis pistas e 120 casos.
O padrão é `--model gpt-6.2-sol --reasoning low --max-tokens 2048`. O limite
inclui o raciocínio. O contrato da resposta exige apenas localizador e citação.

### Alternativa A — execução direta com histórico SQLite

A opção `--execute` envia pedidos potencialmente pagos pela API Chat Completions
usando a variável OPENAI_API_KEY. Para limitar o primeiro ensaio a uma
chamada nova e inspecionar o resultado antes das demais, use os comandos abaixo.

```bash
"$runner" "$dir/plan.json" --db "$dir/sol.db" --limit 1 --execute > "$dir/primeiro.json"
"$runner" "$dir/plan.json" --db "$dir/sol.db" --dry-run | jq '{cached,planned_calls,totals}'
```

Repita o primeiro comando sem `--limit 1` para concluir a amostra. Redirecione
para um arquivo novo. O cache identifica o pedido, incluindo modelo, esforço,
tier e teto de saída. Para a mesma configuração, a seleção completa reaproveita
a amostra. O banco registra o pedido e a resposta bruta. As métricas de uso e
acerto incluem os casos recuperados do cache. A estimativa de entrada cobre
apenas os pedidos selecionados para envio nessa execução. Falhas de transporte
interrompem o lote. Um run ainda marcado como running só deve ser substituído
com `--resume-run ID` após confirmar a interrupção. Pode haver cobrança duplicada
se o servidor já processou a chamada.

O SDK local aceita JSON livre. O adaptador suporta `--service-tier default`,
`auto` e `flex` para modelos compatíveis. Sem a opção, o campo é omitido.
O campo `trials[].service_tier` registra o valor devolvido, quando disponível.
Segundo o [guia Flex](https://developers.openai.com/api/docs/guides/flex-processing)
e a [tabela de preços](https://developers.openai.com/api/docs/pricing), GPT‑6.2
Sol, GPT‑6.2 Astra e GPT‑6.3 Astra não aceitam Flex. O executor rejeita essa
combinação antes da chamada. As [janelas de 2 e 8 horas](https://developers.openai.com/api/docs/guides/background)
pertencem à API Responses e não estão implementadas aqui.

### Alternativa B — Batch API

```bash
"$runner" "$dir/plan.json" --export-batch > "$dir/lote.jsonl"
"$runner" "$dir/plan.json" --batch-results "$dir/retorno.jsonl" > "$dir/resultado.json"
jq '{totals,by_position,center_gap,usage}' "$dir/resultado.json"
```

O primeiro comando produz JSONL para o endpoint `/v1/chat/completions` da
[Batch API](https://developers.openai.com/api/docs/guides/batch). O upload e a
criação do lote são externos ao executor. O segundo comando lê o retorno
local, com a mesma configuração de modelo e seleção. Se houver arquivo de
erros, reúna as linhas dele com as de sucesso. O hash da requisição identifica
cada caso pelo `custom_id`, independentemente da ordem. IDs repetidos ou
desconhecidos são rejeitados. Ausências ficam como missing. O modo Batch não
consulta nem atualiza o banco das chamadas diretas. Evite enviar as mesmas
requisições pelos dois caminhos sem intenção de repetir o experimento.

Em 26/12/2026, a [ficha do Sol](https://developers.openai.com/api/docs/models/gpt-6.2-sol)
indica US$ 2 por milhão de tokens de entrada curta e US$ 10 por milhão de
saída em Standard. Batch custa metade. Para 239.868 tokens de mensagens,
a estimativa de entrada é US$ 0,48 ou US$ 0,24, respectivamente, antes de
envelope, cache e saída. O consumo de saída depende do modelo.

### Leitura das métricas

`totals.accuracy` é a fração de respostas concluídas com localizador e citação
corretos. Respostas inválidas e truncadas entram como falhas. A tabela
`by_position` mostra as duas contagens também em separado. Em `center_gap`,
valores positivos de `edges_minus_center_pp` indicam que o centro teve menos
acertos do que a média de 10% e 90%. A comparação exige as três respostas
estruturalmente válidas da mesma pista e janela. Sem trios completos, o valor
é nulo. A taxa de truncamento e a contagem de trios devem acompanhar a análise.

A regressão `./tools/ocr/tests/kg-position-run.cpp` usa respostas simuladas e
SQLite temporário para conferir seleção, retomada, métricas, rejeição de Flex,
lotes parciais e truncamento. Não foi medida a qualidade do Sol nesta etapa.
