# POC C — âncoras literais por recorte do OCR

O [programa](../../tools/ocr/cli/kg-anchors.cpp) usa um registro de saída
completo de `kg-index.cpp` em formato Chat Completions. Lê o JSON local e
confere o hash do pedido e a correspondência entre a resposta e o índice.
Aceita o estado de revisão quando o esquema passou e a geração terminou com
`stop`. Exige que as citações de controle sejam localizáveis sem ambiguidade.
Não abre bancos de dados.

Mantemos fixos os alvos de PL010 para avaliar a cópia literal separadamente
da interpretação. São 40 formas, 81 termos de questões e 18 pontas de nove
relações. O programa envia os recortes visíveis do OCR, os alvos, o hash
da fonte e o contrato. O modelo não recebe as respostas de controle, os IDs
das evidências associadas nem o raciocínio anterior. Os alvos de termos
já contêm a grafia procurada. Nos vínculos, cada lado recebe a descrição
do respectivo argumento. A tarefa não mede descoberta de entidades.

O [prompt](../../tools/knowledge_graph/prompts/anchors_v1.system.txt) pede
uma passagem literal preferencialmente com 4 a 12 palavras e o identificador
completo do recorte, incluindo a base após `@`. O [contrato](../../tools/knowledge_graph/schemas/kg-anchors-v1.schema.json)
permite abstenção. Cada alvo aparece exatamente uma vez entre `anchors` e
`unresolved`. Exemplo de uma resposta para um único alvo hipotético:

```json
{"schema_version":"kg-anchors-v1","anchors":[{"id":"T2","locator":"PL010:p313:b4@263","text":"dico autem Hilarium et qui ei consentiunt"}],"unresolved":[]}
```

## Executar localmente

Na raiz, em Bash, crie uma pasta nova para as saídas. O caminho do JSON
de entrada deve ser diferente de qualquer arquivo de saída.

```bash
dir=$(mktemp -d)
echo "$dir"
poc=(./tools/ocr/cli/kg-anchors.cpp ./arquivo.json)
"${poc[@]}" --benchmark > "$dir/bench.json"
"${poc[@]}" --simulate > "$dir/control.json"
"${poc[@]}" --validate "$dir/control.json" > "$dir/local.json"
jq '{valid,targets,located,review,errors}' "$dir/local.json"
./tools/ocr/tests/kg-anchors.cpp
```

A simulação copia a primeira citação anterior compatível de cada alvo.
Para relações usa as evidências do argumento de cada lado. Em PL010 o
controle localizou 134/139. Os cinco casos sem suporte anterior foram
`Christus`, `Germinium`, `Gaium`, `Scripturis` e `Nicæam`. Esse controle
exercita o validador e usa informação que fica fora do pedido ao modelo.

## Preparar e executar no Ollama

```bash
opts=(--base-url http://127.0.0.1:11434/v1 --model deepseek-v4.1-flash:cloud
      --format none --max-tokens 160000 --timeout 600)
"${poc[@]}" "${opts[@]}" --dry-run > "$dir/preview.json"
jq '.request.body.messages[1].content|fromjson|.targets' "$dir/preview.json"
```

Somente o comando com `--execute` faz inferência. O modelo cloud pode
transmitir o OCR ao provedor externo e gerar custo. O teto de saída foi
mantido igual ao pedido anterior, sem estimar o consumo desta tarefa.

```bash
"${poc[@]}" "${opts[@]}" --execute > "$dir/model.json"
jq '.result | {usage,finish_reason,status,validation:(.validation|del(.matches))}' "$dir/model.json"
```

Para repetir a validação sem rede, preserve as opções e o registro completo.

```bash
"${poc[@]}" "${opts[@]}" --replay "$dir/model.json" > "$dir/replay.json"
jq '.result.validation.matches | group_by(.kind) | map({kind:.[0].kind,located:length})' "$dir/replay.json"
```

O código 0 aceita abstenções declaradas. Confira sempre `located/targets`.
O código 1 indica falha na resposta e o 2 indica erro na entrada ou execução.
As correspondências exigem citação literal única no recorte indicado, limites
de grafema ICU e inclusão do termo quando solicitado. Os offsets em bytes
UTF-8 incluem a base e usam fim exclusivo. T2 no controle ocupa [1106, 1147)
em PL010:p313:b4. `outside_previous_support` indica ausência de sobreposição
com as citações prévias do alvo. A sobreposição é uma medida geométrica.
A correção da interpretação e a direção das relações continuam em aberto.

## Medida offline de unicidade

[Resultados completos de PL010](PL010-anchor-results.json) para os 23 recortes
visíveis e as 121 citações de controle, incluindo nove adicionais.

| Palavras | Citações elegíveis | Janelas | Únicas no recorte | Na página | Na obra |
|---:|---:|---:|---:|---:|---:|
| 1 | 121 | 747 | 466 | 355 | 229 |
| 2 | 121 | 626 | 606 | 583 | 542 |
| 3 | 115 | 505 | 502 | 493 | 484 |
| 4 | 101 | 390 | 388 | 382 | 381 |
| 5 | 81 | 289 | 288 | 285 | 285 |
| 6 | 63 | 208 | 208 | 208 | 208 |

Uma palavra agrupa grafemas consecutivos de letras ou dígitos. O teste
percorre todas as janelas de uma a doze palavras completamente contidas em
cada citação, preservando pontuação e espaços internos. Conta ocorrências
literais com limites de grafema, inclusive dentro de palavras maiores.
Citações sobrepostas podem contribuir com a mesma janela. As escalas de
página e obra incluem apenas os recortes fornecidos e nunca concatenam
trechos. Janelas maiores selecionam citações mais longas. Os valores não
estimam a precisão do modelo ou de outras obras.
