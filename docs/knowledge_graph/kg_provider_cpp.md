# Extração de conceitos por página em C++23

A [CLI kg-extract](../../tools/ocr/cli/kg-extract.cpp) prepara uma requisição por página para o contrato `kg-navigation-v1`. O [módulo kg_provider](../../tools/ocr/modules/pdfocr.ocr.kg_provider.cppm) usa o tipo JSON do SDK OpenAI e o transporte HTTP de `cpprequests`. Execute da raiz do pdfocr com os [módulos locais](kg_prompts_cpp.md). O programa escreve um objeto JSONL em stdout e diagnósticos em stderr.

## Preparação offline

Use um documento estrutural `chunk-page-v1` ou uma única linha de `kg-prompts.cpp --full`. A linha já determina a variante e a presença de estrutura. A CLI aceita `-` para ler stdin. Salve os arquivos temporários fora do Git, pois contêm o texto integral da página e podem conter a resposta do modelo.

```bash
work=$(mktemp -d)
"$CPPSEMANTICCHUNKER" --mode structural --volume PG026 --page 72 \
    --input teste/PG026/text/1b132de1-447b-40a8-9de4-e57e20a4d01b-072.txt \
    > "$work/page.json"
./tools/ocr/cli/kg-extract.cpp "$work/page.json" --model gemma4 \
    --arm english --structure --dry-run > "$work/preview.json"
./tools/ocr/cli/kg-extract.cpp "$work/page.json" --provider openai \
    --model "${OPENAI_MODEL:?Defina o modelo para a prévia}" --arm ordered --dry-run
```

O padrão é `--dry-run`. Nenhuma chave é necessária na preparação. A opção `--arm` escolhe entre `direct` (padrão), `support`, `ordered`, `english` e `portuguese`. O sinalizador `--structure` inclui as divisões provisórias, mantendo os blocos OCR. Consulte [a comparação de prompts](kg_prompts_cpp.md) para interpretar cada variante.

## Envio opcional

**Somente `--execute` envia o OCR ao endereço configurado.** Pode haver cobrança. Para executar uma configuração, substitua `--dry-run` por `--execute` e redirecione stdout para um arquivo novo. A persistência é opcional.

| Provedor | Endereço | Credencial |
|---|---|---|
| `ollama` (padrão) | Acrescenta `/api/chat` à raiz, por padrão `http://127.0.0.1:11434` | Sem chave por padrão |
| `openai` | `https://api.openai.com/v1/chat/completions` | `OPENAI_API_KEY` |
| `compatible` | Acrescenta `/chat/completions` à base indicada em `--base-url`, incluindo `/v1` se necessário | Sem chave por padrão |

Use `--key-env NOME` para escolher uma variável de ambiente. O valor fica no cabeçalho de autenticação. O transporte não segue redirecionamentos. A CLI exige HTTPS para enviar credenciais fora de localhost.

- `--format schema|json|none` controla a restrição da resposta no provedor. No modo schema, Chat Completions recebe um enum para a versão e um esquema sem `minLength` e `uniqueItems`. O [validador local](kg_validation_cpp.md) verifica o contrato completo em todos os modos.
- `--max-tokens` usa 8192 por padrão. O campo enviado é `num_predict` para Ollama, `max_completion_tokens` para OpenAI e `max_tokens` para compatible.
- `--reasoning` define `reasoning_effort` ou o campo `think` do Ollama. `--tier auto|default|flex` só se aplica a OpenAI. Verifique a compatibilidade do modelo escolhido.
- `--timeout` usa 180 segundos por tentativa. `--retries` aceita de 0 a 5 novas tentativas para HTTP 429, 502, 503 e 504. O padrão é zero. Um Retry-After superior a 60 segundos interrompe a repetição. O limite da resposta HTTP é 16 MiB.

## Reprodução sem rede

Use a mesma entrada e os mesmos parâmetros da execução. Com o JSONL de uma execução anterior, a CLI compara o corpo e o hash da requisição antes de revalidar a resposta bruta. Um envelope avulso do provedor também é aceito, com `request_verified=false` porque sua origem não pode ser conferida.

```bash
./tools/ocr/cli/kg-extract.cpp "$work/page.json" --model gemma4 \
    --arm english --structure --replay "$work/execution.jsonl"
```

A saída contém `prompt`, `request`, `request_sha256` e `mode`. Após envio ou reprodução, `result` inclui o corpo bruto da resposta, o estado e o tempo decorrido. Quando disponíveis, traz também consumo de tokens, motivo do término, extração e relatório de validação. No replay, o tempo mede o processamento local. Um hash coincidente confirma a igualdade da requisição armazenada e da preparada, sem autenticar a resposta.

O código 0 indica preparação concluída ou validação automática aprovada. O código 1 preserva o registro para revisão, inclusive em caso de recusa, truncamento ou resposta inválida. O código 2 indica erro de uso, leitura, configuração ou transporte. Não há validação semântica independente, envio de fac-símile, streaming ou execução em lote nesta etapa.

## Histórico SQLite e retomada

O [módulo de persistência](../../tools/ocr/modules/pdfocr.ocr.kg_store.cppm) usa o wrapper RAII `sqlite3` do SDK. Com `--execute` ou `--replay`, acrescente `--db CAMINHO` para criar ou reutilizar o banco. Guarde-o fora do Git, pois contém o OCR, as requisições e as respostas completas. A prévia rejeita `--db`.

Exemplo offline com a página e o registro da seção anterior, usando um banco novo.

```bash
db="$work/kg.sqlite3"
./tools/ocr/cli/kg-extract.cpp "$work/page.json" --model gemma4 \
    --arm english --structure --replay "$work/execution.jsonl" --db "$db"
./tools/ocr/cli/kg-runs.cpp "$db" --volume PG026 --page 72
./tools/ocr/cli/kg-runs.cpp "$db" --id 1 > "$work/export.jsonl"
```

A [consulta](../../tools/ocr/cli/kg-runs.cpp) abre o banco somente para leitura. Cada linha da página identifica uma tentativa, com modelo, variante, estrutura, estado, tempo, uso de tokens e contagens de conceitos, argumentos e evidências quando disponíveis. Compare o mesmo `source_sha256` e separe os tempos de replay dos tempos de inferência. Use `--id` para exportar uma execução com resultado e reproduzi-la com `--replay`.

- Ao repetir o comando, a CLI devolve o último resultado salvo, inclusive se exigir revisão, com o mesmo `run_id`, `cached=true` e código de saída. A chave inclui modo, requisição completa e metadados do prompt. Em replay, também inclui o hash do envelope e distingue registros de envelopes avulsos.
- `--force` cria outra tentativa e preserva as anteriores. Use também se o modelo por trás de um nome mudou ou se quiser aplicar uma nova versão do validador ao envelope salvo via replay.
- Falhas sem resultado ficam como `failed`. Se não houver resposta anterior, o comando seguinte tenta novamente. Um registro `running` bloqueia chamadas iguais, inclusive com `--force`.
- Se o processo morreu, confirme que ele parou antes de repetir o mesmo comando com `--resume-run ID`. A CLI marca a tentativa como `interrupted` e começa outra. Com `--execute`, o provedor pode já ter processado a requisição original e cobrar novamente.

## Regressões offline

```bash
./tools/ocr/tests/kg-prompts.cpp
./tools/ocr/tests/kg-provider.cpp
./tools/ocr/tests/kg-store.cpp
./tools/ocr/tests/kg-validate.cpp
```

O [teste do provedor](../../tools/ocr/tests/kg-provider.cpp) monta e interpreta envelopes sintéticos em memória, sem servidor. Também compara a preparação individual com cada uma das dez combinações da matriz de prompts.
