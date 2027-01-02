# Índice de questões por obra

A segunda etapa usa a resposta de `kg-work.cpp` salva no SQLite. A CLI
[kg-index.cpp](../../tools/ocr/cli/kg-index.cpp) abre a fonte para leitura,
verifica a integridade da extração e reconcilia as evidências em memória.
Exige uma resposta completa e estruturalmente válida. Os argumentos mantêm
seus IDs e as referências a evidências pendentes. Essas evidências ficam
em `unresolved_evidence_ids` e não podem fundamentar o índice.

O [prompt](../../tools/knowledge_graph/prompts/index_work_v1.system.txt)
e o [contrato](../../tools/knowledge_graph/schemas/kg-work-index-v1.schema.json)
correspondem à etapa 02 do pacote PL010. A questão é local à obra. Duas
posições opostas podem responder à mesma questão. Cada entrada distingue
quem sustenta a posição, quem a apresenta e quem é discutido. A consolidação
de questões entre obras fica para uma etapa posterior.

## Reproduzir o piloto sem rede

Execute na raiz. Os IDs abaixo pertencem aos bancos locais do piloto.
O 22 identifica o resumo usado para delimitação e o 2 identifica a extração
de obra. Para outro banco, confira os IDs e o manifesto.

```bash
work=$(mktemp -d)
./tools/ocr/cli/kg-boundaries.cpp --volume PL010 \
    --work PL010_contra_arianos_auxentium --run 22 --cross-check > "$work/bounds.json"

index=./tools/ocr/cli/kg-index.cpp
source_args=(/tmp/kg-playground.db --run 2 --focus A30,A31 --boundaries "$work/bounds.json")
example=tools/knowledge_graph/works/PL010-index-example.json
"$index" "${source_args[@]}" --validate "$example"
"$index" "${source_args[@]}" --model demo --dry-run > "$work/request.json"
jq '.request.body.messages[1].content | fromjson' "$work/request.json"
```

Sem `--focus`, o escopo cobre todos os argumentos. Com foco, o modelo ainda
recebe o contexto completo da execução original. O validador exige uma entrada
por argumento em foco e vínculos somente dentro desse conjunto. O relatório
`--boundaries` é opcional. Ele precisa do mesmo manifesto e fornece as
referências impressas, sem normalização para um versículo canônico. O exemplo
depende de R8 e do foco A30,A31.

No piloto, o pedido contém 23 blocos, 20 conceitos, 37 argumentos, 112
evidências utilizáveis e oito referências. E65 ficou pendente. O conteúdo
confere com a entrada 02 do pacote após ordenar blocos e evidências por ID
para a comparação. A CLI conserva a ordem de leitura dos blocos.

O [exemplo manual](../../tools/knowledge_graph/works/PL010-index-example.json)
agrupa A30 e A31 sob a questão de unicidade divina. A30 atribui a profissão
a Auxêncio e A31 registra a objeção de Hilário. As quatro citações adicionais
foram localizadas. Em X1, o recorte começa em `PL010:p313:b4@263` e a citação
ocupa o intervalo [380, 444) em bytes UTF-8 do bloco preparado completo.
O fim é exclusivo. A validação exige ocorrência única e limites de grafema.

`valid=true` indica conformidade estrutural e rastreabilidade das citações.
A sobreposição com evidências dos dois argumentos não comprova a interpretação
ou a direção de uma relação. Confira `review` e os `warnings` do índice.
O exemplo retorna `inferred:A31:OBJECTS_TO:A30` para revisão. Mesmo com
validação positiva, o estado é `candidate` e o suporte semântico permanece
`not_evaluated`.

## Replay e cache

`--validate` recebe o índice diretamente. Para simular o transporte, envolva
o exemplo em uma resposta Chat Completions. Use um banco separado para
evitar misturar o histórico de ensaio com as inferências.

```bash
jq -c '{choices:[{finish_reason:"stop",message:{content:tojson}}]}' "$example" > "$work/chat.json"
"$index" "${source_args[@]}" --model demo --replay "$work/chat.json" \
    --db "$work/replay.db" > "$work/run.json"
"$index" "${source_args[@]}" --model demo --replay "$work/run.json" \
    | jq '.result | {request_verified, validation}'
./tools/ocr/tests/kg-index.cpp
```

O envelope avulso não comprova a origem do pedido. O registro completo
permite verificar a correspondência com o pedido reconstruído. Preserve as
opções de modelo, formato e foco. O registro inclui os hashes do manifesto,
pedido original, resposta bruta, prompt, entrada e contrato. Repita o primeiro
replay com o mesmo banco para conferir `cached`. Use `--force` para ignorar o
cache ou `--resume-run ID` para retomar uma execução interrompida no destino.

## Preparar uma inferência

```bash
provider=(--base-url http://127.0.0.1:11434/v1 --model deepseek-v4.1-flash:cloud
          --format none --max-tokens 16384 --timeout 600)
"$index" "${source_args[@]}" "${provider[@]}" --dry-run > "$work/preview.json"
```

Para enviar o pedido, troque `--dry-run` por
`--execute --db "$work/index.db"` e redirecione a saída para outro arquivo.
O modelo com sufixo `:cloud` pode enviar o texto ao provedor externo e gerar
custo mesmo com endpoint local. A opção `--format none` mantém o contrato
na mensagem e a validação local. O registro contém `result.index` e
`result.validation`. Guarde o banco e os arquivos de trabalho fora do Git.

O código de saída é 0 para sucesso, 1 para resposta inválida e 2 para falha
de preparação ou execução.

## Experimento de contrato com a saída completa do PL010

O registro local `arquivo.json` (execução 2 do indexador) foi produzido com
`deepseek-v4.1-flash:cloud`, limite de 160.000 e término `stop`. O provedor
contabilizou 18.713 tokens de entrada e 48.794 de saída. A mensagem contém
campos separados para conteúdo e raciocínio, sem contagens individuais.
Para repetir a auditoria sem enviar o texto, use as opções do pedido original.

```bash
./tools/ocr/cli/kg-index.cpp /tmp/kg-playground.db --run 2 \
    --boundaries /tmp/PL010-bounds.json \
    --base-url http://127.0.0.1:11434/v1 --model deepseek-v4.1-flash:cloud \
    --format none --max-tokens 160000 --timeout 600 --replay arquivo.json
```

O replay desta resposta retorna 1. Após as verificações estruturais, a
auditoria acumula termos sem apoio e erros independentes por entrada ou
vínculo. Em `result.validation.unsupported_terms`, cada registro identifica
o campo, o termo, os IDs usados e os candidatos literais disponíveis nas
evidências e nos blocos. Os candidatos são sugestões de busca. A CLI mantém
intactas as associações originais.

| Verificação local | Resultado original |
|---|---:|
| Argumentos com entrada única | 37/37 |
| Formas com apoio nas citações indicadas | 35/40 |
| Termos das questões com apoio literal | 81/81 |
| Citações adicionais localizadas | 9/9 |
| Vínculos com evidências nas duas pontas | 8/9 |

Em uma cópia de teste, bastou acrescentar E67 a Cristo, E104 ao vínculo
A31 → A30 e três recortes literais. Um recorte em p310/b11 cobre
`Germinium` e `Gaium`. Os outros cobrem `Scripturis` em p313/b6 e
`Nicæam` em p313/b4 antes da mudança de seção. O índice passou na validação
local sem alterar as questões, os titulares, as entidades ou os predicados.
Esse ensaio mede a recuperação de referências e deixa a interpretação em aberto.

Para testar um próximo formato, compare a lista atual de formas com pares
de forma e evidência. Meça a proporção de formas sustentadas, a quantidade de
citações adicionais, os tokens de saída e os vínculos com cobertura bilateral.
Preserve a versão do contrato e o pedido originais para replay.
