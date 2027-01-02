# Experimentos de extração em lote

A [CLI kg-batch](../../tools/ocr/cli/kg-batch.cpp) combina páginas estruturais, modelos, variantes e modos de estrutura. Ela usa o mesmo [histórico de kg-extract](kg_provider_cpp.md) e trabalha com uma fila SQLite. Execute os comandos da raiz do pdfocr.

## Preparar e revisar

Salve o exemplo como `plano.json` ao lado de `page.json`, uma página `chunk-page-v1` como a do [exemplo de preparação](kg_provider_cpp.md#preparação-offline). Os caminhos das páginas são relativos ao manifesto. Ajuste os modelos aos que estiverem disponíveis no servidor.

```json
{
    "pages": ["page.json"],
    "models": [
        {"provider": "ollama", "model": "gemma4"},
        {"provider": "ollama", "model": "segundo-modelo"}
    ],
    "arms": ["direct", "english"],
    "structured": [false, true]
}
```

A matriz gera oito tarefas. As quatro listas são obrigatórias e precisam ter pelo menos um elemento. Cada modelo aceita os campos de `kg-extract` com sublinhado, incluindo `base_url`, `key_env`, `format`, `reasoning`, `tier`, `max_tokens`, `timeout` e `retries`. As variantes disponíveis são `direct`, `support`, `ordered`, `english` e `portuguese`.

```bash
batch=./tools/ocr/cli/kg-batch.cpp
db="$HOME/kg-experimentos.sqlite3"
"$batch" --plan plano.json --dry-run
"$batch" --plan plano.json --db "$db" --batch piloto --enqueue
"$batch" --db "$db" --batch piloto --status
```

A prévia é o padrão de `--plan`. Confira os modelos e endereços antes de executar. Use apenas manifestos e bancos confiáveis, pois definem os destinos e os nomes das variáveis de autenticação. Mantenha os valores das chaves no ambiente e o banco fora do Git. A fila guarda as requisições com o texto OCR completo.

O nome de cada lote é único no banco. Um erro de leitura ou uma requisição duplicada na matriz cancela a inclusão do lote inteiro. Depois de gravar, os arquivos de origem podem ser fechados ou movidos. A consulta `--status` abre o banco somente para leitura e emite um objeto por tarefa, na ordem do plano.

## Executar e retomar

**Somente `--execute` envia dados aos provedores e pode gerar cobrança.** Comece com um limite pequeno.

```bash
"$batch" --db "$db" --batch piloto --execute --workers 2 --limit 3
"$batch" --db "$db" --batch piloto --status
"$batch" --db "$db" --batch piloto --execute --workers 2
./tools/ocr/cli/kg-runs.cpp "$db" --volume PG026 --page 72
```

- `--workers` aceita de 1 a 64, com padrão 1. O limite de concorrência vale por processo. As chamadas HTTP ocorrem fora da transação. O executor usa `std::jthread`.
- `--limit` conta tarefas reivindicadas nesta chamada, inclusive acertos de cache. Zero, o padrão, processa todas as pendências disponíveis. As tentativas HTTP de `retries` podem gerar mais de uma chamada por tarefa.
- Uma execução idêntica já concluída, mesmo em outro lote, fornece o resultado salvo. Respostas em revisão também são reutilizadas. Replays ficam separados. Se outra execução idêntica estiver em andamento, a tarefa permanece pendente. Repita o comando quando ela terminar.
- `--execute --retry-failed` recoloca as falhas sem resposta na fila e processa também as demais pendências. O histórico das tentativas anteriores continua em `kg-runs`.
- Se o processo morreu durante uma chamada, confirme que ele parou. Use `--execute --resume-run ID` com o `run_id` da tarefa em `running`. A tentativa anterior passa a `interrupted` e a tarefa volta à fila. Pode haver cobrança duplicada se o servidor já recebeu a primeira requisição.
- A execução emite JSONL em ordem de conclusão. O código de saída reflete as tarefas processadas nessa chamada. Zero indica sucesso ou nenhuma tarefa disponível, 1 indica revisão e 2 indica falha. Consulte `--status` para verificar o lote inteiro.

Para comparar os resultados salvos, consulte [Avaliação de extrações](kg_evaluation_cpp.md).

## Revisar um lote com vários modelos

Salve este segundo manifesto como `revisores.json` e troque os nomes pelos modelos disponíveis. Cada entrada aceita as mesmas opções de provedor de `models`. O banco de origem também recebe a fila de revisão.

```json
{
    "source_batch": "piloto",
    "judges": [
        {"model": "revisor-a"},
        {"model": "revisor-b"}
    ]
}
```

Confira os destinos e o número de tarefas na prévia. Somente o comando com `--execute` envia os textos e pode gerar cobrança.

```bash
batch=./tools/ocr/cli/kg-batch.cpp
db="$HOME/kg-experimentos.sqlite3"
"$batch" --db "$db" --plan revisores.json --dry-run
"$batch" --db "$db" --plan revisores.json --batch pareceres --enqueue
"$batch" --db "$db" --batch pareceres --execute --workers 2
"$batch" --db "$db" --batch pareceres --status
./tools/ocr/cli/kg-evaluate.cpp "$db" --batch pareceres
```

Cada extração elegível gera uma tarefa por revisor. A fila inclui respostas `valid` ou `review` com estrutura válida e pelo menos um conceito ou argumento. As demais ficam de fora, com diagnóstico em stderr. Se a origem ainda estiver em andamento, crie outro lote de revisão depois que ela terminar. As respostas idênticas já disponíveis no cache de execução serão reutilizadas.

A fila preserva o vínculo com a tarefa e a execução originais. Os metadados do extrator ficam fora da requisição ao juiz. Para inspecionar o histórico de uma extração, use `./tools/ocr/cli/kg-judge.cpp "$db" --run ID --history` com o `source_run_id` exibido por `--status`. Para exportar um parecer, use `./tools/ocr/cli/kg-runs.cpp "$db" --id ID` com o `run_id` do parecer.

## Regressão offline

Execute `./tools/ocr/tests/kg-batch.cpp` para testar concorrência, limite, falha simulada, retomada, isolamento de lotes e cache com SQLite em memória. O diagnóstico da falha simulada em stderr é esperado.

Execute `./tools/ocr/tests/kg-judge-batch.cpp` para testar a seleção das extrações, o cache de revisão e o relatório de três juízes simulados. O teste inclui uma tarefa pendente que gera um aviso em stderr.
