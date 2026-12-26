# Revisão semântica de uma extração

A [CLI kg-judge](../../tools/ocr/cli/kg-judge.cpp) prepara um parecer de segundo modelo sobre uma execução de [kg-extract](kg_provider_cpp.md) ou [kg-batch](kg_batch_cpp.md). O parecer preserva a extração original. Para comparar vários revisores, crie um [lote de pareceres](kg_batch_cpp.md#revisar-um-lote-com-vários-modelos) e consulte o [relatório por configuração](kg_evaluation_cpp.md#comparar-pareceres).

## Preparar uma revisão

Execute da raiz do pdfocr. Consulte a página, escolha o `run_id` da extração e configure um modelo de revisão disponível. O exemplo usa o ID 1. Para reduzir a influência de autoavaliação, prefira um modelo diferente do extrator.

```bash
db="$HOME/kg-experimentos.sqlite3"
judge=./tools/ocr/cli/kg-judge.cpp
./tools/ocr/cli/kg-runs.cpp "$db" --volume PG026 --page 72
run=1
"$judge" "$db" --run "$run" --model modelo-revisor --dry-run
```

A prévia é o padrão e abre o banco somente para leitura. O [módulo de revisão](../../tools/ocr/modules/pdfocr.ocr.kg_judge.cppm) confere o hash da requisição original, revalida o envelope salvo e compara a extração reconstruída com a armazenada. Exige estrutura válida, resposta completa e pelo menos um conceito ou argumento. Aceita extrações com citações em revisão.

O modelo recebe os blocos OCR, a extração, os IDs de evidências localizadas, a validade local e o esquema de resposta. O prompt do extrator, seu identificador de modelo e o histórico de tentativas ficam fora das mensagens. A revisão usa apenas o texto da página.

## Enviar e consultar

**Somente `--execute` envia o OCR e a extração ao provedor e pode gerar cobrança.** O padrão é Ollama local. As opções de provedor, URL, variável de autenticação, formato, tokens, raciocínio, timeout e tentativas seguem [kg-extract](kg_provider_cpp.md#envio-opcional).

```bash
"$judge" "$db" --run "$run" --model modelo-revisor --execute
"$judge" "$db" --run "$run" --history
```

Cada parecer tem seu próprio `run_id`. O histórico lista o ID do parecer, a origem, o modelo, o estado e as contagens. Para exportar e reproduzir o parecer offline, substitua 10 pelo ID retornado pelo histórico. Mantenha o banco e os registros completos fora do Git.

```bash
work=$(mktemp -d)
./tools/ocr/cli/kg-runs.cpp "$db" --id 10 > "$work/parecer.jsonl"
"$judge" "$db" --run "$run" --model modelo-revisor --replay "$work/parecer.jsonl"
```

Um registro exportado exige a mesma requisição de revisão, o mesmo ID de origem e os mesmos hashes de fonte, requisição original e resposta bruta. Um envelope avulso é aceito com `request_verified=false`. A igualdade de hashes não autentica o conteúdo. O cache separa execução e reprodução. Use `--force` para uma nova tentativa. Se o processo já parou, `--resume-run ID` substitui um parecer interrompido. Use o ID do parecer em andamento e mantenha o ID da extração em `--run`. Um novo envio pode gerar cobrança repetida.

## Interpretar o parecer

O contrato `kg-judge-v1` inclui uma justificativa curta em português em cada avaliação. Em `result.judgment.items`, cada conceito e argumento recebe uma avaliação de suporte e relevância. Em `result.judgment.links`, cada par declarado em `arguments[].concept_ids` recebe uma avaliação de suporte. O juiz não cria vínculos novos.

| Campo | Valores |
|---|---|
| `support` | `supported` para suporte integral, `partial` para parcial, `unsupported` para afirmação sem fundamento, `contradicted` para contradição e `uncertain` para dúvida |
| `relevance` | `central`, `secondary`, `irrelevant` ou `uncertain` |
| `evidence_ids` | Subconjunto das citações do item que o validador local aceitou em blocos OCR. Um item `supported` requer pelo menos uma. |

Confira primeiro `result.validation`. O validador exige cobertura integral dos IDs e vínculos, sem duplicatas. Um parecer com estrutura inválida inclui um erro de contrato. Um parecer bem formado pode pedir revisão por falta de suporte, relevância incerta ou problema na extração de origem. A aprovação exige validação local da fonte, suporte integral em todos os itens e vínculos e relevância central ou secundária.

O código 0 indica prévia, consulta ou aprovação automática. O código 1 indica revisão, inclusive recusa, truncamento ou resposta malformada. O código 2 indica erro de uso, origem, armazenamento ou transporte. Uma indicação de possível invenção é um sinal para revisão humana. O juiz também pode errar.

Execute `./tools/ocr/tests/kg-judge.cpp` para testar os contratos offline.
