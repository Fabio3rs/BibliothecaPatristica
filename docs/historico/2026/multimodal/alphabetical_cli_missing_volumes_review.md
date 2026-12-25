# Revisão da retomada por Codex CLI — 2026-11-04

Revisados `scripts/run_alphabetical_index_extraction.py` e
`tools/indexing/alphabetical_analysis_pipeline.py`. Nenhuma sessão Codex ou
inferência foi executada nesta revisão. Não houve alteração nos bancos nem no
código do runner. Foram gerados pré-filtros locais para os dois volumes abaixo.

## Quais são os dois volumes

O corpus tem 407 diretórios reconhecidos com OCR. O banco operacional
`data/alphabetical_analysis.db` tem 405 volumes registrados. A diferença exata é
**PL020 e PL124**, ambos também ausentes de `alphabetical_indices.db`.

| Volume | Arquivos OCR atuais | Evidência e situação |
|---|---:|---|
| PL020 | 611 | Retirado dos bancos após separação do tomo XXI incorporado; há payload e discovery antigos em disco, que não devem ser reutilizados. Índices candidatos no trecho físico 599–607; `ORDO RERUM` a partir de 608. A página 599 mistura conteúdo e início de índice no OCR. |
| PL124 | 667 | OCR atual do tomo CXXIV, refeito após substituição do volume mal identificado. Não tem discovery nem payload alfabético nos diretórios padrão. O índice de santos começa em 637; o índice dos auctaria começa dentro de 644; `ORDO RERUM` começa em 666. |

Os intervalos são pistas verificadas no OCR, não substituem a descoberta regional.
Em PL124, `Aaron sacerdos, 1 julii` e outras entradas remetem a **datas do
martirológio**. Dia/mês deve permanecer literal; não converter o dia em página.
Há erros OCR isolados nos cabeçalhos, portanto a identificação física não pode
depender de um único número impresso reconhecido.

Contexto documental:

- `docs/historico/2026/ocr/recorte_pl020_tomo_xxi_2026-09-04.md`: limpeza de PL020 e proibição de
  reutilizar derivados do antigo volume misto.
- `docs/historico/2026/ocr/plano_expurgo_reprocessamento_volumes_defeituosos_2026-09-02.md`:
  substituição/reprocessamento de PL124 e outros volumes defeituosos.

**Não confundir ausência na descoberta com ausência de importação canônica.**
O banco principal contém 97 volumes. Há 247 volumes com segmentos `owned` na
descoberta, dos quais 216 não estão no principal. Esses conjuntos usam estágios
e históricos diferentes; não é correto afirmar que só faltam duas importações
no banco principal. Os dois acima são os que faltam no inventário de descoberta.

## Revisão do comando proposto

O comando `extract --all-volumes --verbose --model gpt-6-astra
--skip-fingerprint` tem os seguintes efeitos:

- `--all-volumes` seleciona os **407** diretórios, sem filtrar pelos volumes
  ausentes no banco principal. O modo por etapas não usa a política de
  `skip-done` do modo legado.
- `extract` exige `<VOLUME>_filtered_pages.json` em `--output-dir`. PL124 não
  possui esse artefato no diretório padrão. É preciso executar `discover` antes.
- `extract` escreve em `alphabetical_analysis.db`, não no principal.
  `assemble` valida e importa no principal; `run` encadeia as cinco etapas.
- `--skip-fingerprint` permite reaproveitar checkpoints completos mesmo quando
  as entradas/contratos mudaram. Não significa "pular volumes já importados".
  Isso é inadequado para a reconstrução de PL020 após alteração do corpus.
- `--workers` é usado pela verificação de localizadores; não paraleliza o laço
  de volumes nem a extração semântica.
- O runner repassa `--model` ao Codex; não define reasoning effort ou service
  tier por argumento próprio. Não equivale ao cliente HTTP multimodal Flex.
- `run_codex` atualmente não tem timeout de parede nem orçamento por chamada.
  O parâmetro `--limit` deste runner limita volumes, não chamadas de inferência.
- O modo por etapas não expõe `--dry-run`; a opção existente pertence ao parser
  legado. Os testes abaixo usam mocks, sem executar a inferência.

O subprocesso usa `codex exec --ephemeral --sandbox workspace-write`, mantém
logs externos e exige uma confirmação JSON com o caminho esperado do artefato.
A retomada da pipeline acontece pelos arquivos/checkpoints, não por uma sessão
Codex persistida. A referência oficial descreve `--ephemeral` e esses argumentos:
[Codex CLI — comandos de desenvolvedor](https://learn.chatgpt.com/docs/developer-commands?surface=cli).

## Comando recomendado para os dois volumes

Executar na raiz do repositório, dentro da venv:

```bash
python scripts/run_alphabetical_index_extraction.py run \
  --all-volumes --blob 'PL020,PL124' \
  --model gpt-6-astra --use-json --verbose \
  --workers 1 \
  --output-dir data/alphabetical_cli_missing_20261104/payloads \
  --intermediate-root data/alphabetical_cli_missing_20261104/intermediate \
  --log-dir data/alphabetical_cli_missing_20261104/logs
```

Seleção testada: exatamente `['PL020', 'PL124']`. O comando executa
`discover → extract → locate → verify → assemble`, usando os bancos padrão.
Ele chama o agente e, se todas as etapas passarem, importa os volumes no banco
principal. Não usa `--replace`, `--force` nem `--skip-fingerprint`.

O diretório dedicado evita consumir o manifesto antigo de PL020. Os pré-filtros
já preparados ali usam apenas o OCR atual: 35 arquivos candidatos por volume,
incluindo contexto e fronteiras, não 35 páginas de índice comprovadas.

Para inspecionar antes da localização/importação, executar esse mesmo comando
primeiro com `discover` e depois com `extract` no lugar de `run`, mantendo todos
os caminhos. O retorno posterior a `run` retoma checkpoints compatíveis. Não
adicionar `--skip-fingerprint` para forçar o reaproveitamento de artefatos antigos.

Estado, sem inferência:

```bash
python scripts/run_alphabetical_index_extraction.py status \
  --all-volumes --blob 'PL020,PL124'
```

## Validação desta revisão

```bash
.venv/bin/python -m pytest -q \
  tests/test_run_alphabetical_index_extraction.py \
  tests/test_alphabetical_analysis_pipeline.py
```

Resultado: **35 testes passaram**. Também foi testado o parser e a seleção real
dos dois volumes, e executado o pré-filtro determinístico sobre seus 1.278 arquivos
OCR. Não foram testados acesso da conta ao modelo, comportamento do agente ou
qualidade da extração via inferência real.
