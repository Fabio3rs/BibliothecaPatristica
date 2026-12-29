# Comparação de estratégias de leitura

A CLI `kg-mix.cpp` lê um relatório de [fronteiras v2](kg_boundaries_v2_cpp.md),
seleciona uma obra candidata sem bloqueios e prepara cinco conjuntos alternativos
de manifestos para o [playground](kg_work_cpp.md). O processamento é local e
usa o mesmo contador offline de [kg-volume](kg_volume_cpp.md).

## Reprodução no PL010

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-boundaries-v2.cpp --volume PL010 --run 22 --dry-run > "$dir/v2.json"
./tools/ocr/cli/kg-mix.cpp "$dir/v2.json" \
    --work PL010_fragmenta_historica \
    --hints tools/knowledge_graph/works/PL010-fragmenta-context.json \
    --context 1000000 --max-tokens 128000 --reserve 4096 \
    --small-tokens 3000 --group-tokens 8000 > "$dir/mix.json"
jq '.strategies | map_values(del(.calls))' "$dir/mix.json"
jq '.strategies.grouped.calls[] | {sections, message_tokens, fits}' "$dir/mix.json"
```

Para inspecionar o grupo VII–X, selecione pelas seções. A posição na lista
muda quando os parâmetros de agrupamento mudam.

```bash
jq -e '.strategies.grouped.calls[]
    | select(.fits and .sections==["s7","s8","s9","s10"])
    | .manifest' "$dir/mix.json" > "$dir/grupo.json" &&
./tools/ocr/cli/kg-work.cpp "$dir/grupo.json" --model gpt-5.4 \
    --max-tokens 128000 --dry-run > "$dir/pedido.json"
jq '.request.body.messages[1].content | fromjson | .reading_context' "$dir/pedido.json"
```

O contexto histórico acompanha o manifesto. As variantes integrais também
permitem testar o contexto textual de toda a obra com `--section s7` no
`kg-work.cpp`. Nesse caso o alvo muda, e a contagem original para `all`
deve ser refeita. A opção `--isolated` restringe texto e pistas à seção alvo.

## Origem e alcance das pistas

O índice bibliográfico fornece o título e o autor catalogado da obra. Para
cada seção, a ferramenta procura nos primeiros 480 bytes uma indicação de ano
entre parênteses com `an.` ou `anno`. Conserva a expressão completa quando
há incerteza, por exemplo `(an. 363, aut etiam serius)`. O arquivo opcional
[de pistas do PL010](../../tools/knowledge_graph/works/PL010-fragmenta-context.json)
contém citações selecionadas manualmente para pessoas, instituições e lugares.
O campo `when` também pode ser indicado manualmente e tem precedência local.

Cada pista precisa ocorrer uma única vez na seção. O planejador associa o
localizador e o playground confere a citação no trecho antes de montar o pedido.
O [complemento do prompt](../../tools/knowledge_graph/prompts/work_context_v1.txt)
distingue o autor catalogado das vozes presentes nos documentos. Um lugar pode
designar uma sede episcopal, um concílio ou o destino de uma carta. A rubrica
pode trazer uma data editorial. Somente os blocos de OCR fornecem evidências.
A correspondência literal não valida a interpretação histórica.

## Medições locais nos 15 fragmentos

| Estratégia | Material por pedido | Pedidos | Tokens de entrada somados |
|---|---|---:|---:|
| whole | Obra integral | 1 | 66.410 |
| whole_context | Obra integral com pistas | 1 | 67.849 |
| isolated | Seção isolada | 15 | 79.662 |
| context | Seção com pistas | 15 | 84.041 |
| grouped | Seções com pistas, agrupando as pequenas | 9 | 77.102 |

As contagens somam os conteúdos das mensagens de sistema e usuário com
`o200k_base`. Incluem o contrato interno, os identificadores e as pistas.
A reserva cobre o envelope e o schema externo. O planejador bloqueia pedidos
quando mensagens, reserva e saída excedem a janela. O manifesto bloqueado
fica nulo. Um grupo excessivo volta a pedidos individuais. Uma seção grande
demais permanece bloqueada. Para recortes internos use o plano de fronteiras v2.
A janela de 32.000 com saída de 8.192 bloqueou as duas variantes integrais.

O agrupamento preserva a ordem. Os limites de tamanho usam o JSON dos blocos
de cada seção, antes de somar as instruções. Com teto de 8.000 tokens por
grupo, classificar seções de até 2.000, 3.000 e 5.000 tokens como pequenas
produziu 13, 9 e 8 pedidos, respectivamente. Com 3.000, formaram-se dois grupos,
VII–X e XI–XIV. As demais seções ficaram separadas.

Os 41 pedidos das cinco variantes foram preparados em modo local, com
recontagem das mensagens e conferência dos trechos na ordem original. O pedido
integral sem pistas permaneceu idêntico ao anterior. A regressão
`./tools/ocr/tests/kg-mix.cpp` verifica isolamento, citações inválidas,
agrupamento e orçamento. Não houve inferência.

Para avaliar o efeito das pistas, compare `isolated` com `context` e `whole`
com `whole_context`. Para medir o efeito do agrupamento, compare `context`
com `grouped` nos fragmentos VII–X e XI–XIV. Registre por fragmento as omissões,
trocas de voz, evidências válidas e truncamentos. Ao comparar IDs entre respostas,
use também a identidade da chamada, pois os identificadores são locais.
