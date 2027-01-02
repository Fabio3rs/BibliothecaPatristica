# Segunda leitura dos Fragmenta historica em PL010

O piloto usa as páginas físicas 318–343 do [experimento de escopo](kg_contexto_escopo.md).
O banco local de escopo contém quatro resultados D válidos. Os registros 12–15
correspondem a s1–s4. Cada unidade tem até 2 mil tokens de vizinhança por lado.

| Unidade | Argumentos | Conceitos locais | Evidências |
|---|---:|---:|---:|
| s1 | 35 | 17 | 26 |
| s2 | 43 | 11 | 60 |
| s3 | 35 | 11 | 45 |
| s4 | 40 | 11 | 44 |
| Total | 153 | 50 | 175 |

Codex propôs 14 ligações a partir dos argumentos e de citações selecionadas
das extrações, sem reler as páginas de OCR ou chamar outro provedor.
O [plano](../../tools/knowledge_graph/works/PL010-consolidation.json)
registra as hipóteses. Cada ponta identifica seção, argumento e evidência.
A [CLI](../../tools/ocr/cli/kg-consolidate.cpp) reproduz a montagem do grafo
e verifica as referências. A descoberta semântica ainda depende da leitura
do modelo. Os hashes identificam os pedidos, não as respostas.

## Resultado que merece revisão

| Fonte | Argumento | Leitura sobre o reino de Cristo |
|---|---|---|
| p. 322, b35 | s1/a29/e20 | O sínodo atribui a Marcelo um reino sem princípio nem fim. |
| p. 334, b7 | s3/a19/e21 | Os orientais atribuem a Marcelo um reino que acabaria com o mundo. |
| p. 342, b4 | s4/a33/e35 | Os próprios orientais professam um reino sem fim. |

Fundir os dois primeiros relatos em uma única posição de Marcelo apagaria
a disputa sobre como ler seu livro. A terceira passagem distingue a posição
dos acusadores da tese que eles atribuem ao adversário. A extração integral
C1 (registro 4, a18, a45, a60) também preservou essas três proposições.
Este caso demonstra a utilidade de explicitar o vínculo, sem estabelecer
superioridade de D em recuperação.

O plano inclui sete ligações entre unidades não adjacentes e sete entre
vizinhas. Todas ficam em revisão. Os quatro resultados registram avisos de
cobertura. Não houve deduplicação de conceitos, revisão histórica independente
ou medição de precisão e revocação. O campo stance foi preservado como recebido.
Em s4/a36, por exemplo, a citação condena a proposição que o argumento relata.

## Reprodução local

O banco é um artefato local. Execute da raiz com o histórico original.

```bash
dir=$(mktemp -d)
db=.work/kg_benchmark_v1/PL010-scope/sol.db
plan=tools/knowledge_graph/works/PL010-consolidation.json
cli=./tools/ocr/cli/kg-consolidate.cpp
"$cli" "$db" "$plan" > "$dir/graph.json"
jq -e '[(.units|length),([.units[].arguments|length]|add),
        ([.units[].concepts|length]|add),([.units[].evidence|length]|add),
        (.links|length)] == [4,153,50,175,14]' "$dir/graph.json"

# Inspecionar as citações e os titulares de cada par
jq '. as $g | def ponta($p): $g.units[$p[0]] |
    {argumento:.arguments[$p[1]], evidencia:.evidence[$p[2]]};
    .links[] | {relation,reason,origem:ponta(.from),destino:ponta(.to)}' "$dir/graph.json"

# Regressão com evidência existente que pertence a outro argumento
jq '.links[0].from[2]="e1"' "$plan" > "$dir/bad.json"
rc=0
"$cli" "$db" "$dir/bad.json" > "$dir/rejected" || rc=$?
test "$rc" = 2 && test ! -s "$dir/rejected"
```

## Inferência estruturada da segunda passagem

A [CLI de inferência](../../tools/ocr/cli/kg-consolidation.cpp) recebe o grafo
gerado acima. Para outra obra, o plano de montagem pode ter `links: []`.
Somente os dados das unidades entram no pedido. As 14 ligações propostas no
piloto ficam fora dele. O [prompt](../../tools/knowledge_graph/prompts/consolidation_v1.system.txt)
e o [schema](../../tools/knowledge_graph/schemas/kg-consolidation-v1.schema.json)
definem a resposta. O campo `work` identifica a obra. As chaves dos objetos
`arguments`, `concepts` e `evidence` incluem a unidade, como `s1:a29`.
O pedido conserva os avisos originais e mantém os hashes de proveniência no
relatório local.

Na raiz, após a montagem com o mesmo `dir` acima, execute os dois modos offline.

```bash
infer=./tools/ocr/cli/kg-consolidation.cpp
"$infer" "$dir/graph.json" --dry-run --compact > "$dir/E1.json"
"$infer" "$dir/graph.json" --dry-run > "$dir/E2.json"
jq '{variant:.prompt.variant,counts,tokens}' "$dir"/E[12].json
```

| Variante | Argumentos | Conceitos | Citações | Sistema | Dados | Formato | Entrada estimada |
|---|---:|---:|---:|---:|---:|---:|---:|
| E1 compacta | 153 | 50 | 0 | 533 | 17.683 | 958 | 19.174 |
| E2 documentada | 153 | 50 | 175 | 533 | 35.317 | 958 | 36.808 |
| E3 por questão, exemplo simulado | 3 | 3 | 9 | 533 | 1.861 | 958 | 3.352 |

Contagem local com tiktokencxx e `o200k_base` sobre os conteúdos das duas
mensagens e o JSON de `response_format`. O provedor pode contabilizar o formato
e o envelope de outra maneira. O limite configurável de 128.000 tokens de saída
é uma reserva de planejamento. Não houve inferência remota. E1 mantém IDs
de evidência e só aceita relações inferidas. E2 inclui os textos das citações
e os localizadores. Os dois modos usam o mesmo contrato de saída.

Para E3, use a resposta estruturada de E1 em `topics.json`. Se tiver salvo uma
execução completa, extraia `.result.consolidation` com jq. O exemplo seleciona
a primeira questão. Repita para cada questão desejada.

```bash
"$infer" "$dir/graph.json" --compact --validate "$dir/topics.json"
issue=$(jq -er '.issues[0].id' "$dir/topics.json")
"$infer" "$dir/graph.json" --topics "$dir/topics.json" --issue "$issue" \
    --dry-run > "$dir/E3.json"
```

E3 valida os IDs e a cobertura da resposta compacta contra o grafo fornecido.
Use a mesma versão do grafo, pois o JSON de resposta isolado não contém
o hash da entrada. O exemplo medido usou uma seleção simulada de s1:a29,
s3:a19 e s4:a33 para a questão sobre o fim do reino de Cristo. A seleção
inclui as evidências dos argumentos e dos conceitos vinculados. O total de E3
para a obra depende de E1 e da soma dos pedidos por questão.

O [validador](../../tools/ocr/modules/pdfocr.ocr.kg_consolidation.cppm)
confere o formato, as referências, a cobertura e a compatibilidade de cada
ponta com sua evidência. As relações conectam posições de unidades distintas
na mesma questão. A aprovação estrutural sempre preserva `review_required`.
O campo `valid` não atesta a interpretação histórica.

A CLI usa `gpt-6.2-sol` como modelo padrão do piloto e aceita `--model`,
`--max-tokens`, `--base-url` e `--key-env`. Somente `--execute` envia o
pedido ao provedor e pode gerar cobrança. `--replay arquivo` reproduz um
envelope ou registro local. Ambos aceitam `--db destino.db` para cache e
histórico. A regressão offline é `./tools/ocr/tests/kg-consolidation.cpp`.

## Primeira inferência E2 e revisão do contrato

O GPT-6.2 Sol com esforço baixo terminou com `stop` em 278.962 ms.
O provedor registrou 36.550 tokens de entrada e 24.673 de saída. O pedido
original era o da tabela anterior. A resposta contém 48 entidades, 44 grupos
de conceitos, 9 questões, 156 posições para os 153 argumentos, 27 relações
e 8 avisos. As questões q7 e q9 reuniram 51 e 32 argumentos, respectivamente.

A relação r6 opõe o relato de uma inspeção que teria confirmado acusações
contra Atanásio (s3:a27) ao relato da fabricação de acusações (s3:a12).
As duas vozes estão na mesma seção. A hipótese merece revisão separada.
O contrato continua exigindo seções diferentes. A resposta integral permanece
em revisão. A cópia com 26 relações passa na validação estrutural e inclui
6 vínculos marcados como explícitos e 20 inferidos pelo modelo.

Seis dos 14 pares de argumentos propostos no piloto reapareceram, sem exigir
a mesma direção ou predicado. Nos seis houve coincidência das duas evidências.
São r2, r10, r14, r16, r22 e r26. A amostra de referência é exploratória.
Os outros 20 pares precisam de avaliação independente.

A relação r14 preserva as atribuições concorrentes a Marcelo. A posição
s4:a33 sobre a duração do reino foi classificada em q9, enquanto s1:a29 e
s3:a19 ficaram em q8. Essa divisão impede ligar os três argumentos pela
mesma questão. O prompt revisado pede questões mais específicas, admite
múltiplas classificações e exige verificar os prefixos das seções antes
de emitir relações. O novo E2 mede 36.948 tokens estimados, com 673 de
sistema. A eficácia da revisão ainda requer nova inferência.

### Auditar uma resposta existente sem nova chamada

Execute com o grafo original. O modo `--validate` aplica as regras locais
atuais ao JSON extraído. Um replay do registro completo exige o mesmo
pedido, inclusive o texto exato do prompt. O exemplo preserva o original.

```bash
base=.work/kg_benchmark_v1/PL010-consolidation
out=$(mktemp -d)
infer=./tools/ocr/cli/kg-consolidation.cpp
jq '.result.consolidation' "$base/E2-sol.json" > "$out/original.json"
rc=0
"$infer" "$base/graph.json" --validate "$out/original.json" > "$out/report.json" || rc=$?
test "$rc" -le 1 || exit "$rc"
jq -e '.eligible_relation_ids | type == "array"' "$out/report.json" || exit 1
jq --slurpfile audit "$out/report.json" \
    '.relations |= map(select(.id as $id | $audit[0].eligible_relation_ids | index($id) != null))' \
    "$out/original.json" > "$out/filtered.json"
"$infer" "$base/graph.json" --validate "$out/filtered.json"
```

Uma falha no schema ou nas posições impede a classificação das relações.
Quando a estrutura de base é válida, o relatório lista os IDs elegíveis
e preserva cada relação rejeitada com seu motivo em `rejected_relations`.

## Streaming e progresso com Gradus

A CLI de consolidação ativa streaming por padrão. O [módulo de streaming](../../tools/ocr/modules/pdfocr.ocr.kg_stream.cppm)
usa a sessão da Gradus em stderr. O painel mostra tempo decorrido, eventos SSE,
estimativa de tokens visíveis, taxa média desde o início e tempo sem eventos.
Zero eventos indica que ainda não chegou nenhum fragmento SSE. Em stderr
redirecionado a Gradus usa texto simples e atualizações periódicas.

A estimativa usa o200k_base sobre o texto acumulado, no máximo uma vez por
segundo durante a geração e uma vez ao final. O consumo informado pelo
provedor fica em `.result.usage`, quando disponível. A CLI solicita a inclusão
de uso no streaming da OpenAI. A contagem local exclui raciocínio oculto.
O total de saída é desconhecido até o fim, por isso não há porcentagem.

A execução abaixo pode gerar cobrança. Configure a credencial no ambiente.
O diretório novo evita sobrescrever os arquivos de tentativas anteriores.

```bash
dir=.work/kg_benchmark_v1/PL010-consolidation
run=$(mktemp -d "$dir/E2-XXXXXX")
echo "$run"
./tools/ocr/cli/kg-consolidation.cpp "$dir/graph.json" \
    --model gpt-6.2-sol --reasoning low --max-tokens 128000 \
    --timeout 1800 --db "$dir/sol.db" --stream \
    --stream-log "$run/stream.jsonl" --execute > "$run/result.json"
```

O arquivo JSONL é opcional. Use um caminho inexistente. Cada linha contém
`elapsed_ms` e um evento `start`, `delta`, `usage`, `done` ou `interrupted`.
Um encerramento abrupto pode deixar apenas o prefixo. Em outro terminal,
substitua o caminho pelo valor impresso acima.

```bash
tail -F CAMINHO/stream.jsonl
```

O JSON em stdout é emitido apenas após o término e a validação. Em uma
resposta recebida por streaming, `.result.stream` contém `events`,
`first_text_ms` e `visible_tokens`. O envelope salvo para replay é reconstruído
a partir dos eventos. Os fragmentos de uma transferência interrompida servem
para diagnóstico e não continuam automaticamente em outro pedido. O timeout
é o limite da transferência inteira. A opção `--no-stream` mantém o transporte
anterior e permite reproduzir registros criados com esse modo e o mesmo
prompt. A alteração de transporte muda o hash do pedido. Um acerto de cache
devolve o resultado salvo sem abrir uma nova conexão nem criar um JSONL.

## Avaliação das relações

O [juiz cego J2](kg_relation_judge.md) reúne os pares das duas inferências e recupera o contexto de OCR para uma avaliação independente.
