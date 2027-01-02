# Índice v2 com âncoras integradas

A [CLI experimental](../../tools/ocr/cli/kg-index-v2.cpp) lê a mesma extração
`kg-work-v1` do índice anterior. O [prompt](../../tools/knowledge_graph/prompts/index_work_v2.system.txt)
pede questões, entidades, atribuições, relações e âncoras em uma chamada de
indexação. A extração de obra continua sendo uma etapa prévia. O [contrato
v2](../../tools/knowledge_graph/schemas/kg-work-index-v2.schema.json) é
independente do v1. Para comparar os dois, guarde os resultados separadamente.

Cada forma ou termo inclui a própria citação. Uma entidade ou questão precisa
de pelo menos uma ocorrência. Essa escolha pode reduzir a cobertura de temas
implícitos e deve ser avaliada junto à taxa de localização.

```json
{
  "term": "Hilarium",
  "locator": "PL010:p313:b4@263",
  "text": "dico autem Hilarium et qui ei consentiunt"
}
```

Cada relação identifica separadamente `source_anchor` e `target_anchor`
com `locator` e `text`. A atribuição de voz e as referências impressas
continuam usando IDs de evidência com a possibilidade de `extra_evidence`.

## Preparação local

Na raiz, em Bash, use o banco de extração e o relatório do piloto.
O ID 2 corresponde ao banco local de obras. Os comandos abaixo usam uma
pasta nova. Defina `OPENAI_MODEL` com o modelo que pretende avaliar e
`OPENAI_API_KEY` no ambiente para executar a chamada. O valor de 32768
é um exemplo de teto e precisa ser adequado ao modelo e ao escopo.

```bash
dir=$(mktemp -d)
echo "$dir"
base=(./tools/ocr/cli/kg-index-v2.cpp /tmp/kg-playground.db --run 2
      --boundaries /tmp/PL010-bounds.json --timeout 600)
api=(--model "${OPENAI_MODEL:?defina OPENAI_MODEL}" --format schema --max-tokens 32768)
"${base[@]}" "${api[@]}" --dry-run > "$dir/preview.json"
./tools/ocr/tests/kg-index-v2.cpp
```

Para restringir a comparação, acrescente `--focus A30,A31` à lista
`base` antes do dry-run. O contexto de leitura continua completo.
A opção `--reasoning` é opcional. Confira o suporte do modelo antes de
usá-la. Sem `--base-url`, a CLI prepara o pedido do SDK para OpenAI.

## Inferência opcional

Os comandos com `--execute` podem enviar OCR a um serviço externo e gerar
custo. Escolha qual executar. Use arquivos de saída diferentes por tentativa.
A opção `--db` registra histórico e cache no destino. Para medir uma nova
inferência do mesmo pedido, use `--force` com o banco de destino.

```bash
"${base[@]}" "${api[@]}" --execute --db "$dir/index.db" > "$dir/openai.json"
```

```bash
ollama=(--base-url http://127.0.0.1:11434/v1 --model deepseek-v4.1-flash:cloud
        --format none --max-tokens 160000)
"${base[@]}" "${ollama[@]}" --execute --db "$dir/index.db" > "$dir/ollama.json"
```

## Comparação

O resumo abaixo aceita um ou mais registros. Para comparação controlada
confira os hashes, o formato, os limites, o esforço de raciocínio e o
estado do cache. As opções de exemplo diferem entre provedores. A taxa de
localização sozinha favorece respostas com poucas âncoras. Compare também
cobertura, abstenções, alertas e vínculos por argumento. Ausência de dados de
uso permanece nula. Um replay mede o tempo da validação local.

```bash
jq 'select(.prompt.kind=="kg-work-index-v2" and .result) |
    .request.body as $b | .result as $r | $r.validation.anchors as $a |
    {model:$b.model, provider:.request.provider, mode, cached,
     system:.prompt.system_sha256, input:.prompt.user_sha256,
     format:($b.response_format.type // "none"), reasoning:$b.reasoning_effort,
     limit:($b.max_completion_tokens // $b.max_tokens),
     valid:$r.valid, finish:$r.finish_reason, elapsed_ms:$r.elapsed_ms,
     requested:(.prompt.focus_argument_ids|length),
     entries:($r.index.entries|length), links:($r.index.links|length),
     issues:($r.index.issues|length), entities:($r.index.entities|length),
     warnings:($r.index.warnings|length),
     anchors:($a|del(.matches,.review)), review:($a.review|length),
     usage:$r.usage}' "$dir"/*.json
```

O [validador](../../tools/ocr/modules/pdfocr.ocr.kg_index_v2.cppm) distingue
ocorrência literal, recuperação única por espaços e falha. A citação
restaurada precisa conter o termo. Os offsets UTF-8 incluem a base do
recorte e usam fim exclusivo. Sugestões de edição ficam para revisão.
A projeção local reutiliza as verificações de atribuição, referências e
cobertura do v1. Analise tanto `validation.review` quanto
`validation.anchors.review`. Pode haver uma âncora fora do suporte anterior
mesmo quando o par de citações cobre ambos os argumentos. Validade estrutural
não assegura a direção da relação ou a correção histórica.

Para conferir um registro salvo com as mesmas opções sem nova inferência,
use `"${base[@]}" "${api[@]}" --replay "$dir/openai.json"`.
O modo `--validate arquivo.json` espera apenas o objeto de índice v2.
A CLI retorna 0 em caso de sucesso, 1 para resposta inválida e 2 para
erro de preparação ou execução.

## Ensaio offline em PL010

O exemplo reconstruído combina as saídas anteriores do índice e do
[experimento de âncoras](PL010-anchor-replay.md). Foram 138 ocorrências
literais e uma recuperada por espaçamento, com uma origem de vínculo fora
das evidências anteriores de A18. A reconstrução testa a integração e o
replay. Precisamos de uma execução nova para medir tokens e cobertura da
geração conjunta em cada modelo.

Para validar o [exemplo reconstruído](../../tools/knowledge_graph/works/PL010-index-v2-example.json)
com todos os argumentos, execute na raiz. Na política atual o exemplo
retorna 1. A origem A18 não se sobrepõe às evidências originais. O teste
por lado encontrou 17 de 18 extremidades sobrepostas.

```bash
./tools/ocr/cli/kg-index-v2.cpp /tmp/kg-playground.db --run 2 \
    --boundaries /tmp/PL010-bounds.json \
    --validate tools/knowledge_graph/works/PL010-index-v2-example.json \
    | jq '{valid, errors, anchors:(.anchors|del(.matches))}'
```

## Revisão morfológica latina opcional

Acrescente `--wordswasm` a `--validate`, `--replay` ou `--execute` para
obter sugestões locais. O [módulo C++](../../tools/ocr/modules/pdfocr.ocr.kg_latin.cppm)
usa GIO e GObject para chamar o executável `wordswasm` presente no PATH.
O [ensaio de PL010](PL010-wordswasm.md) registra a versão usada e a base.
O executável é dispensável para o fluxo padrão.

Para reproduzir a execução do GPT-5.4 sem rede, use o JSON completo salvo
e as opções originais do pedido. O código de saída 1 é esperado para este
registro, que contém quatro erros de ancoragem.

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-index-v2.cpp /tmp/kg-playground.db --run 2 \
    --boundaries /tmp/PL010-bounds.json --model gpt-5.4 \
    --max-tokens 128000 --timeout 600 --replay arquivo-index-v2.json \
    --wordswasm > "$dir/replay.json" || test $? = 1
jq '.result.validation.latin' "$dir/replay.json"
./tools/ocr/tests/kg-latin.cpp
```

A CLI considera somente termos ausentes de uma citação já localizada
univocamente. Filtra palavras de escrita latina pelo ICU e envia as grafias
distintas em um lote `analysis-v4` pela entrada padrão. Compara as entradas
regulares pelo par dicionário e ID dentro do mesmo lote. O termo precisa ser
uma palavra. Um candidato mantém a grafia do OCR, o intervalo UTF-8
do bloco preparado com fim exclusivo, as entradas compartilhadas e as
leituras alternativas da grafia observada.

Em PL010, `rex` produziu a sugestão `regis` em `PL010:p311:b6`, bytes
[924, 929). A análise verbal de `rego` também aparece. O erro `missing_term`
continua visível até a revisão. A sugestão não muda o OCR, o índice, a
validade ou o pedido ao modelo.

O relatório fica em `result.validation.latin` ou diretamente em `latin`
com `--validate`. `skipped` contém os casos fora do escopo e `unmatched`
os casos consultados sem entrada comum. `analysis_sha256` identifica
a saída do lote. As sugestões são calculadas na leitura do cache ou após
salvar o resultado no SQLite. Guarde o JSON de saída para preservar a
análise local. Se o executável falhar, consulte `latin.error` e stderr.

## Reconciliação de âncoras

Use `--reconcile` para acrescentar um segundo relatório local. Ele inclui
o WordsWASM quando existe uma citação localizada com um termo ausente.
O pedido ao provedor, a resposta bruta, o índice recebido e o resultado
estrito permanecem iguais. É possível ativar ou desativar a opção ao
ler o cache. A anotação é calculada em memória e sai no JSON de stdout.

### Replay de PL010 sem rede

Na raiz do projeto, em Bash, use o registro completo de morfologia.

```bash
dir=$(mktemp -d)
echo "$dir"
./tools/ocr/cli/kg-index-v2.cpp /tmp/kg-playground.db --run 2 \
    --boundaries /tmp/PL010-bounds.json --model gpt-5.4 \
    --max-tokens 128000 --timeout 600 --replay arquivo-morfologia.json \
    --reconcile > "$dir/replay.json" || test $? = 1
jq '.result.validation.reconciliation |
    {valid,errors,anchors:(.anchors|{total,located,by_method,unresolved})}' "$dir/replay.json"
jq '.result.validation.reconciliation.anchors.matches[] |
    select(.method!="literal")' "$dir/replay.json"
```

O código de saída continua seguindo a validação estrita. O replay acima
retorna 1. Com `--validate`, forneça apenas o índice e leia `.reconciliation`
no nível superior. Não use `--execute` para reavaliar uma resposta salva.

### Critérios de localização

O [resolvedor](../../tools/ocr/modules/pdfocr.ocr.kg_resolution.cppm) usa
os blocos visíveis em ordem de leitura. Os intervalos são relativos ao bloco
preparado, em bytes UTF-8, com início inclusivo e fim exclusivo. Os trechos
de cada segmento precisam ser únicos dentro do recorte e respeitar grafemas.

| Método | Condição |
|---|---|
| `literal` | Trecho exato no recorte informado. |
| `whitespace` | Diferença apenas nas sequências de espaços, tabs e quebras de linha. |
| `locator_recovered` | Ocorrência literal única em toda a entrada visível e na mesma seção do localizador informado. |
| `cross_block` | Sufixo e prefixo de dois recortes consecutivos na mesma página e seção, incluindo o recorte indicado. Exige pelo menos quatro bytes por parte e admite variação de espaços na junção. |
| `editorial_gap` | Duas partes de pelo menos oito bytes no mesmo recorte, separadas por uma nota curta entre parênteses iniciada por Vid. ou Cf. O texto omitido e os offsets ficam em `omitted`. |
| `morphological` | Na citação única localizada pela busca estrita, uma só ocorrência de uma palavra compartilha uma única entrada lexical com o termo. As demais leituras ficam em `morphology`. |

A projeção interna usa a grafia observada somente para conferir o vínculo
com a evidência. O campo `position_method` registra como a citação foi
localizada quando houve recuperação morfológica. Cada segmento traduzido
para evidência recebe um ID local ou reutiliza uma evidência idêntica.
O relatório por âncora distingue `position_resolved`, `lexical_match` e
`semantic_support`. Os casos de junção, nota e morfologia ficam em revisão.
Uma seção comum restringe a busca, mas não comprova autoria. Alternativas
ambíguas e sugestões de Levenshtein não são promovidas a localizações.

### Resultado do ensaio

O [relatório compacto](PL010-reconciliation.json) inclui os quatro casos
recuperados. O índice original tinha 135 âncoras literais. A reconciliação
localizou 139 de 139 em 141 segmentos. As quatro ocorrências adicionais
foram Escrituras em outro recorte, Evangelho entre recortes, a forma
`regis` para `rex` e uma nota omitida em A16. Os testes não avaliam a
correção histórica ou semântica.

O primeiro relatório usava a política v1. A [política v2](kg_scripture_cpp.md)
recuperou os oito marcadores e identificou sete extremidades para revisão,
agrupadas em cinco trechos. A validação de cada relação agora verifica a
âncora de origem e a de destino separadamente. Para repetir as regressões,
execute `./tools/ocr/tests/kg-resolution.cpp`,
`./tools/ocr/tests/kg-index-v2.cpp` e `./tools/ocr/tests/kg-scripture.cpp`.
