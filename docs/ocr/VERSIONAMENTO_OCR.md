# Versionamento de OCR

`data/ocr_versions.db` guarda cada leitura de uma página com o texto completo, o modelo e os prompts que a produziram. O módulo [`ocr_versions_db.py`](../../ocr_versions_db.py) grava e consulta o banco, e `main2.py` registra uma versão a cada OCR. O arquivo `.txt` do volume continua sendo a cópia usada pelo restante do pipeline.

## Consultar e comparar

```bash
python scripts/ocr_versions_cli.py history PL001 15
python scripts/ocr_versions_cli.py current PL001 15 --text
python scripts/ocr_versions_cli.py diff PL001 15
python scripts/ocr_versions_cli.py diff --ids 41 42
python scripts/ocr_versions_cli.py search --volume PL001 --reason verify_failed --current-only
python scripts/ocr_versions_cli.py engines
python scripts/ocr_versions_cli.py stats
```

O diff é calculado na hora, a partir dos textos guardados. Quando os hashes são iguais, o módulo responde sem comparar o conteúdo.

> **Cuidado com `revert`:** o comando marca a versão escolhida como corrente e grava `000015.txt` na pasta do volume. Os arquivos do corpus usam nomes como `<uuid>-015.txt`, portanto o texto original não é substituído. Até isso ser corrigido no código, restaure o `.txt` manualmente depois de reverter.

## O que fica registrado

O esquema executável está em `_SCHEMA_SQL`, no próprio módulo.

| Tabela | Conteúdo |
|---|---|
| `ocr_engine_versions` | Combinação de engine, modelo e prompts, com o texto integral dos prompts e seus hashes |
| `ocr_results` | Texto de cada execução, hashes do texto e da imagem, motivo, duração e indicação da versão corrente |

Os hashes são SHA-256. O hash do prompt de usuário é calculado sobre o template com `{placeholders}`, não sobre o texto preenchido da página. Assim, mudar um prompt cria uma nova combinação mesmo quando `prompt_key` continua igual.

### Prompt utilizado (`prompt_key`)

| Valor | Leitura |
|---|---|
| `PROMPT` | VLM recebe a imagem, sem rascunho |
| `PROMPT_VERIFY_TESSERACT` | VLM recebe a imagem e o rascunho do Tesseract |
| `PROMPT_VERIFY_LLM_VS_TESSERACT` | VLM recebe a imagem, o Tesseract e a leitura anterior |
| `tesseract_cache`, `tesseract_direct` | Leitura auxiliar do Tesseract |
| `legacy_unknown` | Texto importado sem origem conhecida |
| `canonical_file_import_v1` | Texto importado do arquivo durante a normalização de páginas duplicadas |

Nos dois modos de verificação, `meta_json` guarda `tesseract_text_hash`, o hash do rascunho enviado. O ID da leitura anterior não é gravado.

### Motivo (`reprocess_reason`)

| Valor | Origem |
|---|---|
| vazio | Primeira leitura |
| `verify_failed` | A página não passou em `--verify-fix` |
| `verify_forced` | Correção pedida com `--force` |
| `judge_reprocess` | Reprovada pelo avaliador LLM |
| `tesseract_intermediate` | Rascunho do Tesseract usado em uma correção |
| `tesseract_cache_warm` | Preenchimento antecipado do cache |
| `legacy_unknown` | Importação de `.txt` existentes ou do cache antigo do Tesseract |
| `canonical_filesystem_reconciliation` | Normalização de páginas duplicadas |

Com `--do-not-reprocess-compare`, os motivos de verificação recebem o sufixo `_do_not_reprocess_compare`.

## Gravação e concorrência

- **Troca de versão** — `record_ocr_result` desativa a versão anterior e insere a nova na mesma transação `BEGIN IMMEDIATE`. Se o processo parar no meio, a anterior continua corrente.
- **Repetição** — a mesma imagem, combinação de modelo e prompts e texto devolvem o registro existente. A função não altera qual versão é a corrente, mesmo que o registro encontrado seja antigo.
- **Processos paralelos** — o banco usa WAL e espera até 30 segundos por uma escrita concorrente. Cada worker abre a própria conexão depois do `fork`.
- **Falha no registro** — `main2.py` informa o erro no log e mantém o OCR da página. Nesse caso, o `.txt` pode existir sem uma versão correspondente.

## Importar leituras existentes

```bash
python scripts/backfill_versions.py --dry-run --volumes PL001
python scripts/reingest_tesseract_cache.py --dry-run
```

O primeiro importa os `.txt` do corpus. O segundo importa as leituras de `data/tesseract.db`. Retire `--dry-run` para gravar.

## Limites conhecidos

- O versionamento não identifica qual arquivo `traineddata` foi usado. A chave do cache do Tesseract combina imagem, idiomas e pré-processamento. Ao trocar um modelo e manter o nome, recalcule as entradas com `--tesseract-cache-force`.
- Ao registrar uma leitura `tesseract_cache`, `main2.py` torna corrente a versão mais recente entre as demais. Ela pode não ser a que estava corrente antes, por exemplo depois de um `revert` ou de dois registros de cache seguidos.
- `patristica_pipeline/ingest.py` guarda em `pages.ocr_result_id` a versão corrente no momento da ingestão. O campo fica vazio quando o banco ou a versão não existe, e a ingestão não confere se o `.txt` tem o mesmo texto dessa versão.

## Reprocessamento seletivo por modelo vigente

`scripts/reprocess_current_ocr.py` seleciona somente `ocr_results.is_current=1`
cujo `ocr_engine_versions.model` corresponde exatamente a `gpt-5-mini`, nas
coleções PG e PL. Inclui volumes subdivididos como `PG007.01` e `PL115-1`.
Não basta haver uma versão histórica desse modelo. A consulta lê apenas
metadados, em conexão SQLite somente leitura, mantendo um volume por vez em memória.

Simulação (padrão; nenhuma chamada a modelo ou alteração de OCR):

```bash
python scripts/reprocess_current_ocr.py --dry-run --jobs 11 --procs 2
```

Execução com o mesmo modelo destino padrão de `patristicagrega.sh`:

```bash
python scripts/reprocess_current_ocr.py --execute \
  --algorithm ollama --llm-model qwen3.5:397b-cloud \
  --jobs 11 --procs 2 --omp-threads 2
```

Para OpenAI, informe explicitamente o modelo destino com `--algorithm openai`
e `--llm-model MODELO`; a chave é herdada de `OPENAI_API_KEY`. O script não armazena
seu valor. `JOBS`, `PROCS`, `OMP_THREADS`, `ALGORITHM` e `LLM_MODEL` também podem
definir os padrões por variáveis de ambiente.

Cada volume roda em um subprocesso Python independente. `--jobs` controla os
volumes simultâneos; `--procs` controla o multiprocessing Pool dentro de cada
`main2.py`. Assim, `--jobs 11 --procs 2` permite até 22 workers de páginas.
As threads do supervisor apenas aguardam subprocessos, sem executar o OCR.
Não há teto arbitrário de concorrência.

As chamadas usam `--verify-fix --force --pages 4,15,638`, por exemplo. `--pages`
restringe exatamente as páginas físicas, prepara imagens ausentes e não inclui
as páginas intermediárias. `--first`/`--last`, quando usados diretamente no
`main2.py`, restringem adicionalmente essa lista. `--refresh-pages` não equivale
a esse filtro e não pode ser combinado com `--pages`.

`--force` pula a verificação determinística inicial. A correção continua usando
o texto anterior e o Tesseract; `--do-not-reprocess-compare` desativa esse uso.
O motivo registrado é `verify_forced`. A gravação permanece a cargo do
versionamento existente do `main2.py`, com WAL e `busy_timeout`.

Filtros adicionais: `--collections PG`, `--volumes PG001 PL020`, `--limit 10`
(páginas em ordem de volume/página), `--source-model`, `--pdf-dir` e `--out`.
Os padrões são `/homessddata/patristica` para PDFs e `teste/` para saída.
Um `--db` alternativo só é permitido na simulação, pois o `main2.py` grava
em `data/ocr_versions.db` relativo à raiz do repositório.

Cada invocação cria um diretório novo em `.work/ocr_reprocess_current/` contendo:

- `plan.json`: contagens e configuração;
- `volumes/VOLUME.json`: páginas, IDs e hashes de origem, comando previsto;
- `volumes/VOLUME.execution.json`: comando e seleção efetivamente executados;
- `logs/VOLUME.log`: saída do `main2.py`, sem buffering do Python;
- `volumes/VOLUME.results.json`: conferência de cada página;
- `results.jsonl` e `execution_summary.json`: progresso e resultado por volume;
- `excluded.jsonl`: registros com localizadores inválidos ou `current` ambíguo.

PDFs ausentes ficam registrados no plano do volume e não são executados.
Antes de iniciar cada volume, a seleção é conferida novamente; páginas cuja
versão atual mudou são puladas. Um lock por volume evita duas instâncias deste
script escrevendo nele simultaneamente. Esse lock não coordena invocações
independentes do `main2.py` ou dos shells antigos.

Após cada processo, o script confere a nova versão corrente, seu modelo e o hash
do arquivo exportado. Código de saída zero do `main2.py` sozinho não confirma
sucesso: falhas de worker podem ser capturadas internamente. `recorded` significa
gravação confirmada, **não** aprovação da qualidade da transcrição.

Para acompanhar, use `tail -f CAMINHO_DA_EXECUCAO/logs/PG001.log` ou
`tail -f CAMINHO_DA_EXECUCAO/results.jsonl`. Ctrl+C encerra os grupos de processos
ativos e interrompe o envio de novos volumes. Para continuar, repita o comando:
a seleção é reconstruída pelo banco, e páginas cujo modelo corrente já mudou
saem da fila. Isso não garante exatamente uma cobrança após interrupção durante
uma requisição. Não há retry adicional do supervisor; o `main2.py` conserva
seus retries internos. Examine resultados `unconfirmed` antes de repetir.
