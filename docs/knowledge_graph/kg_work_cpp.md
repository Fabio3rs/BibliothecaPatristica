# Playground de KG por obra em C++23

O [piloto PL010](kg_piloto_pl010.md) compara a leitura do texto de Hilário e do
anexo de Auxêncio com a leitura isolada do anexo. A obra, neste experimento, é
a seleção revisável do [manifesto](../../tools/knowledge_graph/works/PL010-piloto.json).
A seleção exclui parte das páginas 307–313. Os rótulos s1 e s2 identificam
seções sem fornecer nomes de autores ao modelo.

## Preparar pedidos sem rede

Na raiz do pdfocr, usando o launcher e o SDK locais, troque `demo` pelo
identificador do modelo a estudar. Cada comando emite um registro JSON em stdout.

```bash
work=$(mktemp -d)
cli=./tools/ocr/cli/kg-work.cpp
pilot=tools/knowledge_graph/works/PL010-piloto.json
model=demo
"$cli" "$pilot" --model "$model" --dry-run > "$work/obra.json"
"$cli" "$pilot" --model "$model" --section s2 > "$work/contexto.json"
"$cli" "$pilot" --model "$model" --section s2 --isolated > "$work/isolada.json"
jq -r '.request.body.messages[1].content | fromjson | {target,ids:[.blocks[].id]}' "$work/contexto.json"
```

| Experimento | Entrada | Alvo | Trechos visíveis | Tokens das mensagens |
|---|---|---|---:|---:|
| C | Seleção inteira | Tudo | 23 | 7.031 |
| D | Seleção inteira | s2 | 23 | 7.032 |
| B com corte manual | Somente s2 | s2 | 2 | 2.095 |

Medições locais com `tiktoken` 0.8.0 e `o200k_base`, somando separadamente
o conteúdo das mensagens de sistema e usuário, incluindo o esquema no texto.
Faltam a moldura de chat e eventual cobrança por `response_format`. Conferir
o uso devolvido pelo provedor. A CLI não verifica automaticamente a janela
do modelo. O limite padrão de saída é 8.192 tokens.

Em D, repetir com `--section s1` para cobrir a seleção. A chave `target` fica
por último no JSON enviado para preservar o prefixo entre chamadas. O ganho de
cache no provedor ainda precisa ser medido. Para o controle por página, consultar
[kg-extract](kg_provider_cpp.md), lembrando que o contrato antigo não mede voz.

## Executar ou reproduzir

Apenas `--execute` usa a rede. O SDK C++ chama Chat Completions com esquema
estrito. A execução real pode gerar cobrança e envia o texto selecionado.
Use um identificador válido em `model` e defina `OPENAI_API_KEY` no ambiente.
Para um servidor compatível, use `--base-url http://127.0.0.1:8080/v1` e,
quando necessário, `--key-env NOME_DA_VARIAVEL`. Uma base personalizada não
herda automaticamente a chave da OpenAI.

```bash
"$cli" "$pilot" --model "$model" --section s2 --execute \
    --db "$work/historico.db" > "$work/resultado.json"
"$cli" "$pilot" --model "$model" --section s2 \
    --replay "$work/resultado.json" > "$work/revalidado.json"
```

Repetir as mesmas opções de modelo, base, raciocínio e saída no replay.
Um registro exportado exige correspondência da requisição e do manifesto.
Um envelope Chat Completions avulso recebe `request_verified=false`. O SDK
devolve JSON já analisado e `raw_response` guarda sua resserialização.
A tabela `kg_runs_v1` armazena manifesto, hashes, pedido, resultado, validação,
duração e uso disponível. `--force` ignora o cache local e `--resume-run ID`
retoma uma reserva interrompida. Manter os registros e o banco fora do Git.

## Delimitar outra obra

```bash
"$cli" --inspect teste/PL010/text/*-313.txt | jq 'select(.block_id=="b4")'
```

A inspeção gera uma linha por bloco, com texto preparado, ID, SHA-256 e
extremos do bloco inteiro. Copiar os metadados do bloco para `spans`, retirar
`text`, indicar página física em `page` e seção em `section` (s1, s2, …).
Usar o manifesto do piloto como modelo. Atualizar `work_key` e `volume`.
A CLI lê arquivos de `<corpus>/<volume>/text/*-<página>.txt`, com raiz
`teste` ou `--corpus`. Apenas as páginas indicadas são abertas. O manifesto
inteiro é verificado inclusive no modo isolado.

- A entrada é XML UTF-8 bem formado com raiz `pagina`. O leitor rejeita DTD e
  preserva texto visível e espaços, juntando palavras hifenizadas na quebra de
  linha dentro do bloco. Há diferenças possíveis frente ao adaptador Python
  para XML defeituoso e casos Unicode raros. Um hash divergente interrompe o uso.
- O hash é do **bloco preparado inteiro**. Os bytes [start_byte, end_byte)
  contam a partir do início desse bloco, depois de interpretar XML e juntar
  palavras. O ICU exige fronteiras de grafemas. Trechos devem ser não vazios,
  ordenados e sem sobreposição. Lacunas permitem excluir notas e aparato.
- Em `PL010:p313:b4@263`, o sufixo indica o início do recorte no bloco.
  `result.validation.evidence_matches[].prepared_block` traz a posição da
  citação no bloco preparado. Os segmentos de `candidates` são relativos ao
  recorte. Não usar esses offsets diretamente no arquivo XML.

## Contrato e revisão

O [prompt](../../tools/knowledge_graph/prompts/extract_work_v1.system.txt)
usa `kg-work-v1`, derivado de `kg-navigation-v1`. Cada argumento acrescenta
`speaker` (titular da proposição) e `stance` (tratamento pelo autor principal).
As opções são `endorsed`, `refuted`, `reported`, `hypothetical`, `editorial`
e `uncertain`. Conferir manualmente se o modelo distingue a rubrica editorial,
a posição do adversário e a resposta do autor.

Cada conceito e argumento requer ao menos uma evidência literal do alvo.
Evidências de contexto adicionais são permitidas. Citação ambígua, apenas
normalizada, em local incorreto, resposta vazia ou truncada exigem revisão.
Validade local não certifica atribuição, suporte semântico ou cobertura.
Os lotes, juiz e métricas por página ainda usam o contrato anterior.

Códigos de saída — 0 para prévia ou resultado válido, 1 para resultado a
revisar e 2 para falha de entrada, configuração ou execução. A regressão
`./tools/ocr/tests/kg-work.cpp` funciona sem rede.

## Ollama Cloud pelo servidor local

Com a sessão do Ollama autenticada, preparar a prévia do experimento D com

```bash
./tools/ocr/cli/kg-work.cpp tools/knowledge_graph/works/PL010-piloto.json \
    --base-url http://127.0.0.1:11434/v1 --model deepseek-v4.1-flash:cloud \
    --format none --section s2 --dry-run
```

O [modelo](https://ollama.com/library/deepseek-v4.1-flash:cloud) anuncia 1M de
contexto. A [Ollama Cloud](https://docs.ollama.com/capabilities/structured-outputs)
ainda não oferece saída estruturada obrigatória. Em `--format none` o pedido
omite `response_format`, mantém o esquema no prompt e valida o JSON localmente.
O padrão continua `schema`. Ao trocar `--dry-run` por `--execute`, o Ollama
local envia o contexto para processamento remoto e pode consumir créditos.

## Reconciliação offline das evidências

Executar a partir do histórico SQLite de uma extração completa de `kg-work`.
O comando usa os trechos enviados na requisição salva. O banco é aberto
somente para leitura. Nenhuma chamada ao modelo é feita.

```bash
work=$(mktemp -d)
./tools/ocr/cli/kg-reconcile.cpp /tmp/kg-playground.db --run 2 > "$work/revisao.json"
jq '.summary, .validation.errors' "$work/revisao.json"
jq '.changes[] | {action,before,after}' "$work/revisao.json"
jq '.validation.evidence_matches[] | select(.accepted == false)' "$work/revisao.json"
```

A política `kg-work-reconcile-v1` confere os hashes da requisição, mensagem do
usuário e manifesto. Revalida o envelope salvo e exige que a extração corresponda
à resposta original. Rejeita respostas truncadas ou estruturalmente inválidas.
Preserva as citações já aceitas. Para uma correção automática, exige um único
candidato literal ou normalizado e uma única ocorrência em todo o contexto
após compactar sequências de espaço, tabulação e quebra de linha. Mantém
caixa, acentos, pontuação e separação entre palavras.

Uma troca de bloco exige mesma página e seção. Quando o bloco indicado está
ausente, a página precisa ter uma só seção visível. Um recorte isolado limita
a verificação ao contexto recebido. Uma seção pode conter mais de uma voz.
A validação textual não confirma a interpretação do argumento.

O relatório contém a cópia corrigida em `extraction`, o histórico de cada
alteração em `changes`, a lista de IDs pendentes em `summary.pending` e a nova
validação com offsets em `validation`. O código 0 indica validação aprovada,
1 indica relatório gerado com pendências e 2 indica erro ou entrada inelegível.

No piloto PL010 com DeepSeek, a execução 2 passou de 95 para 112 citações
aceitas em 113. Houve 14 trocas de bloco e 3 restaurações de espaços e quebras
de linha. E65 permaneceu em revisão porque a mesma frase ocorre na página 312
e no anexo da página 313. A regressão sintética roda com
`./tools/ocr/tests/kg-reconcile.cpp`.
