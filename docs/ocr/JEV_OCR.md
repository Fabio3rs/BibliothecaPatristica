# Avaliação visual JEV dos recortes de OCR

O filtro de [infer.py](../../infer.py) vem desligado. A [CLI C++23](../../tools/ocr/cli/jev.cpp)
usa o [módulo de avaliação](../../tools/ocr/modules/pdfocr.ocr.jev.cppm) e o modelo
`typesafe-ai/jev-1.14.0`. O transporte v2 usa
[System One via Vercel](https://vercel.com/docs/ai-gateway/sdks-and-apis/typesafe)
em `POST https://ai-gateway.vercel.sh/typesafe/v1/systemone`.
As três perguntas usam `type: "noul"` e o cliente lê `answers.<id>.noul`.
O envio de imagens segue o [contrato da TypeSafe](https://docs.typesafe.ai/api/system-one.md)
com `assets`, referência no `state` e `TypeSafe-Danger-Zone-Images: true`.
O gateway já aceitou recortes preparados com bordas brancas.
O validador de índices continua independente.

## Dimensões e bordas

O [pré-processamento v2](../../tools/ocr/modules/pdfocr.ocr.jev_image.cppm) usa
`import leptonica;` para respeitar o [intervalo de 280 a 1568 pixels por eixo](https://docs.typesafe.ai/images#limits).
Imagens dentro desse intervalo conservam os bytes originais. Se o maior lado
ultrapassar 1568 px, a CLI reduz a imagem proporcionalmente. Depois centraliza
o recorte com bordas brancas até completar o mínimo em cada eixo, sem ampliar
as letras. Quando sobra um pixel, ele fica à direita ou embaixo. A CLI
codifica imagens alteradas em PNG. O BLOB original permanece intacto.

`--payload` inclui a imagem preparada da mesma forma que `--evaluate`.
`--dry-run` apenas seleciona os IDs.

## Execução local sem rede

Use `cxx_execute` com Clang 23.1.2 na raiz do projeto. A CLI usa
`import argparse;` do SDK e a linkagem automática de `.cxx.conf`.
Consulte `./tools/ocr/cli/jev.cpp --help` para ver as opções e os exemplos. O cliente usa
`import cpprequests;` para HTTP e JSON e `import openssl;` para base64.
O [módulo de persistência](../../tools/ocr/modules/pdfocr.ocr.jev_storage.cppm)
usa `import sqlite3;` do pacote `sqlite3cpp`. O Python coordena os workers,
passa a imagem pela entrada padrão e lê a decisão já gravada pelo C++.

```sh
export CXX="$HOME/.llvm/toolchains/llvmorg-23.1.2/bin/clang++"
export PATH="$(dirname "$CXX"):$PATH"
export PKG_CONFIG_PATH="$HOME/.local/sdk/lib/pkgconfig:$PKG_CONFIG_PATH"
./tools/ocr/tests/jev.cpp
./tools/ocr/cli/jev.cpp --payload < noise/line_39980.png | python -c 'import json,sys; print(json.load(sys.stdin)["questions"])'
echo '{"answers":{"destroyed":{"type":"noul","noul":0.98},"recoverable":{"type":"noul","noul":0.02},"multiple":{"type":"noul","noul":0.02}}}' | ./tools/ocr/cli/jev.cpp --replay
python -m pytest -q tests/test_infer_jev.py
```

O payload contém a imagem em base64. Evite salvá-lo em logs. O limite é
16 MiB para a entrada PNG ou JPEG e 1 MiB para a resposta. O modo
`--replay` não grava no banco e aceita também o campo legado `probability`. A CLI devolve JSON em stdout e diagnósticos
em stderr. Os códigos de saída são 0 para sucesso, 1 para falha e 2 para uso inválido.

## Avaliação direta das imagens do banco

A CLI usa `ocr.db` por padrão. Use `--db caminho.db` para outro banco.
Para conferir a seleção localmente, sem chave, gravação ou envio, rode

```sh
./tools/ocr/cli/jev.cpp --evaluate --pending --limit 10 --dry-run
./tools/ocr/cli/jev.cpp --payload --line-id 39980 | python -c 'import json,sys; print(json.load(sys.stdin)["questions"])'
```

A prévia de pendências requer a tabela `jev_evaluations`. Em outro banco,
prepare-a uma vez com `./tools/ocr/cli/jev.cpp --init-db caminho.db`.

Com `AI_GATEWAY_API_KEY` exportada, os comandos a seguir fazem chamadas
pagas. Escolha um deles conforme a quantidade desejada.

```sh
./tools/ocr/cli/jev.cpp --evaluate --line-id 39980
./tools/ocr/cli/jev.cpp --evaluate --pending --limit 10 --jobs 2
./tools/ocr/cli/jev.cpp --evaluate --pending --all --jobs 4
```

O comando lê `lines.line_image`, grava em `jev_evaluations` no modo
`audit` e emite JSONL por ordem de conclusão com `line_id` e `run_id`.
Preserva o status e a transcrição. Um ID explícito permite repetir a avaliação.
O modo original com imagem em stdin continua sem gravação.

### Prioridade das pendências

Por padrão, `--pending` usa `--order divergence`. Cada nome de modelo
contribui com um voto, usando a versão atual mais recente em `line_versions`
por `updated_at DESC, id DESC`, mesmo que haja mais de um provedor.
O agrupamento usa `text_hash` como identidade da transcrição. Espaços,
pontuação e acentos podem distinguir duas versões. Os votos têm peso igual,
incluindo Tesseract e textos curtos.

A divergência é `1 - top_votes / model_count`, onde `top_votes` conta
os votos no texto mais frequente. A saída também informa `distinct_texts`.
Em empate, a seleção prefere mais modelos, mais textos distintos e o menor ID,
nessa ordem. Linhas com menos de dois modelos ficam por último e recebem
`disagreement: null`. A ordem mede desacordo exato, sem medir a distância
entre os textos ou estimar a probabilidade de dano físico.

A consulta calcula a prioridade uma vez por execução e confere a elegibilidade
de cada linha antes do envio. `--dry-run` mostra a ordem de seleção. Com
múltiplas threads, as respostas pagas podem chegar em outra ordem.
Para recuperar a ordem crescente dos IDs, use `--order id`. Essa ordem
também é usada quando o banco não possui a tabela `line_versions`.

O lote seleciona linhas com imagem, fora de `processing`, sem sucesso
registrado para a linha, modelo e versões atuais do transporte, questionário e
pré-processamento. As linhas do transporte v1 voltam a ser elegíveis e podem
gerar novas cobranças. A seleção
considera também avaliações feitas pelo inferidor com outro recorte da mesma
linha. Falhas podem ser tentadas novamente na próxima execução.

Por padrão são quatro threads. `--limit` vale para a soma das threads.
Use um único processo por banco para evitar envios duplicados entre processos
independentes. `--all` avalia todas as linhas elegíveis.

### Recuperação de falhas HTTP

A [política do cliente](../../tools/ocr/modules/pdfocr.ocr.jev_retry.cppm) faz
até duas repetições por imagem (três chamadas no total). Use
`--max-retries 0` para desativar as repetições ou escolha um valor até 10.
Por exemplo, `./tools/ocr/cli/jev.cpp --evaluate --pending --limit 100 --jobs 4 --max-retries 3`
autoriza até quatro chamadas por linha. Se a conexão cair depois de o servidor
processar o POST, uma repetição pode gerar outra cobrança.

- Para [HTTP 429](https://vercel.com/docs/ai-gateway/rate-limits), o cliente
  respeita `Retry-After` em segundos ou data HTTP. Na ausência de valor válido,
  espera 1, 2, 4, 8, 16 e depois 32 segundos, com até 250 ms de variação aleatória.
  Um 429 ou um pedido explícito de espera pausa os novos envios de todas as
  threads do mesmo processo. Processos distintos do `infer.py` não compartilham a pausa.
- A lista de [erros HTTP transitórios do AI SDK](https://github.com/vercel/ai/blob/main/packages/provider/src/errors/api-call-error.ts)
  inclui ainda 408, 409 e 5xx. O cliente repete também falhas de DNS, conexão,
  timeout e transferência. Erros de imagem, JSON inválido e HTTP 400 não são repetidos.
- A CLI escreve as repetições em stderr. O SQLite e o JSONL recebem um só
  resultado final por avaliação. Após falha isolada, o lote continua e termina
  com código 1 se alguma linha falhou definitivamente nessa execução.
- Como proteção local, o lote para de distribuir linhas após HTTP 401, 402,
  403, 404, falha de TLS, chave inválida ou espera solicitada superior a
  cinco minutos. Também para após `max(10, 2 × jobs)` falhas consecutivas
  de serviço depois das repetições. Avaliações em andamento podem terminar.
  Falhas na gravação continuam interrompendo o lote.
- Para retomar, execute novamente com `--pending`. Um resultado bem-sucedido
  já gravado para as versões atuais impede nova seleção daquela linha.

Para inspecionar uma única chamada paga, use
`./tools/ocr/cli/jev.cpp --evaluate --line-id 1 --debug-response`. A última resposta HTTP bruta do
gateway sai em stderr, inclusive em caso de erro HTTP. Quando disponíveis,
confira `usage.input_tokens`, `usage.output_tokens` e `provider_metadata`.
Para guardar a resposta, redirecione stderr para um arquivo privado fora do
repositório. Erros podem incluir partes da requisição. A saída em stdout
continua sendo a decisão resumida. A opção também funciona com imagem em stdin.

## Inferência com chamadas pagas

No filtro visual, `./tools/ocr/cli/jev.cpp --evaluate` e a ativação explícita de `--jev-filter` no
inferidor enviam o recorte ao JEV. Configure `AI_GATEWAY_API_KEY` no ambiente.
Faça o primeiro teste em uma cópia pequena do banco, com o backend OCR habitual.

```sh
python infer.py --db copia.db --jev-filter audit --jobs 1 --limit 5 --run-id jev-piloto
```

- `audit` registra as probabilidades e prossegue com a inferência normal, que
  também escreve no banco. Não é uma simulação.
- `apply` pode mudar o estado da linha para `skipped` antes da transcrição.
  A gravação da avaliação e a mudança de estado são atômicas. As transcrições,
  revisões e pontuações anteriores ficam preservadas nessa operação.
- O filtro de tamanho continua anterior ao JEV. O limite de linhas vale por
  passagem, somando os workers. Uma segunda passagem com `--reprocess-below`
  pode gerar novas cobranças. Não há cache entre tentativas.
- Cada linha passa pela avaliação JEV antes dos backends OCR,
  usando o mesmo recorte e o semáforo global de API. Erros de serviço ou
  respostas inválidas mantêm o OCR. Uma falha de persistência interrompe o
  worker. O modo JEV é incompatível com `--dry-run`, `--auto-refuse`,
  reexecução do Tesseract e recálculo de scores.

## Histórico em SQLite

O comando `--init-db` aplica o [esquema inicial](../../ocr-jev-v1.sql) e as
migrações [v2](../../ocr-jev-v2.sql) e [v3](../../ocr-jev-v3.sql) em uma transação.
Pode ser repetido. O cliente System One grava `transport_version=2`,
`questionnaire_version=1` e `preprocessing_version=2`. Avaliações anteriores
ao ajuste de dimensões continuam na versão 1 de pré-processamento e passam a
ser elegíveis para nova avaliação. A inicialização do
filtro prepara a tabela antes dos workers. Para preparar outro banco que já
tenha a tabela `lines`, sem rodar a inferência, use
`./tools/ocr/cli/jev.cpp --init-db copia.db`.

O worker chama `./tools/ocr/cli/jev.cpp --evaluate --store DB ID RUN MODE STATUS SOURCE`.
A linha precisa estar em `processing`. O argumento `STATUS` identifica o estado
anterior à reserva. A transação começa após a chamada HTTP. Um erro do serviço
gravado retorna sucesso com `applied=false` e um código em `error`.

Cada avaliação concluída ocupa um registro em `jev_evaluations`, inclusive quando o mesmo
`run_id` volta a avaliar a mesma linha. As respostas não entram em `line_versions`
nem no consenso. Os campos `source_width`, `source_height` e `source_sha256`
identificam o recorte de origem. Os campos `sent_width`, `sent_height` e
`image_sha256` identificam a imagem preparada para o envio. Em caso de falha
antes do preparo, as dimensões ficam nulas e `image_sha256` conserva o hash
da origem. Os campos novos ficam nulos nos registros históricos. A imagem e a chave não são copiadas
para o histórico. A exclusão da linha com chaves estrangeiras ativas também
remove seu histórico, inclusive durante uma reamostragem destrutiva.

| Probabilidade de resposta afirmativa | Pergunta resumida | Condição v1 |
|---|---|---|
| `destroyed_probability` | Praticamente todos os caracteres estão irrecuperáveis? | ≥ 0,98 |
| `recoverable_probability` | É possível recuperar algum trecho significativo? | ≤ 0,02 |
| `multiple_probability` | Há duas ou mais linhas distintas, ignorando diacríticos soltos? | ≤ 0,02 |

Os três valores são REAL independentes, sem arredondamento adicional. A
recomendação `would_skip` exige as três condições simultâneas. O campo
`applied` registra se o descarte foi efetivado. Em caso de falha, as três
probabilidades e a recomendação ficam NULL e `error_code` indica a razão.

```sql
SELECT e.id, l.page_id, l.line_index, e.line_id, e.prior_status,
       e.transport_version, e.questionnaire_version, e.preprocessing_version,
       e.source_width, e.source_height, e.sent_width, e.sent_height,
       e.destroyed_probability, e.recoverable_probability, e.multiple_probability,
       e.would_skip, e.applied, e.error_code, e.created_at
FROM jev_evaluations AS e JOIN lines AS l ON l.id = e.line_id
WHERE e.run_id = 'jev-piloto'
ORDER BY e.id;
```

## Juiz de transcrições

O [jev-judge.cpp](../../tools/ocr/cli/jev-judge.cpp) compara uma transcrição com a imagem.
Usa C++23, o módulo local `icu_uc` da ICU 74 e o mesmo transporte System One,
preparo v2, política de retry e execução concorrente do filtro visual.
O [Jev 1.16](https://vercel.com/changelog/typesafe-ais-jev-1-16-now-available-on-ai-gateway)
é o padrão do juiz. O suporte visual é experimental. O filtro anterior
continua usando o Jev 1.14.

### Prévia local

```sh
./tools/ocr/tests/jev_judge.cpp
./tools/ocr/cli/jev-judge.cpp --mode score --line-id 311929 --dry-run
./tools/ocr/cli/jev-judge.cpp --mode choice --line-id 311929 --dry-run
./tools/ocr/cli/jev-judge.cpp --mode benchmark --reference reviewed --min-length 80 --limit 10 --dry-run
./tools/ocr/cli/jev-judge.cpp --mode benchmark --reference consensus --volume PL180 --min-length 80 --limit 10 --dry-run
```

A prévia abre o banco em leitura, dispensa chave e lista as tarefas JSONL.
O resumo em stderr indica linhas, candidatas, exclusões, acertos de cache e
chamadas previstas sem retries. O JSONL inclui os textos. Guarde-o em local
privado. O limite conta linhas com trabalho pendente, cada uma podendo gerar
várias chamadas. O benchmark com duas ordens gera até 24 chamadas por linha.
Uma falha transitória pode gerar cobranças adicionais.

### Avaliação paga e análise

Exporte `AI_GATEWAY_API_KEY` e substitua `--dry-run` por `--evaluate` para
autorizar o envio de imagens e textos. Exemplos de execuções independentes:

```sh
./tools/ocr/cli/jev-judge.cpp --mode benchmark --min-length 80 --limit 3 --seed 42 --jobs 2 --evaluate
./tools/ocr/cli/jev-judge.cpp --mode score --pending --limit 10 --jobs 4 --evaluate
./tools/ocr/cli/jev-judge.cpp --mode choice --pending --limit 10 --permutations 2 --evaluate
./tools/ocr/cli/jev-judge.cpp --report RUN_ID | jq '.scores.substitution, .choices'
```

Use `--db` para selecionar outro SQLite, `--model` para uma versão específica
do Jev e `--max-retries` de 0 a 10. A concorrência padrão é de quatro linhas.
As tarefas de cada linha são sequenciais. Use um processo por banco.
As opções de seleção por ID e por lote são mutuamente exclusivas.
O lote percorre IDs crescentes. A saída segue a ordem de conclusão.

O juiz examina as transcrições brutas antes da normalização, incluindo
`reviewed_text`, `qwen_text`, `tesseract_text` e todo o histórico de
`line_versions`. Quebras de linha reais ou escapadas e marcas de digitalização
excluem o recorte. A última avaliação visual bem-sucedida da imagem original
com versões atuais e `multiple_probability >= 0.50` também exclui o recorte.
Na ausência de avaliação prévia não há consulta paga adicional.
A análise local exige uma faixa de tinta significativa em dois limiares do
perfil vertical. É uma heurística sensível a inclinação, ruído e cortes.
Todos os modos são de auditoria. O juiz preserva revisões, estados e exportação.

- `score` envia uma vez cada texto distinto, com seis perguntas `noul`.
  Usa a versão atual mais recente de cada modelo por data e ID. Normaliza em
  NFC, ignora espaços ao agrupar e conserva o espaçamento normalizado de uma
  representante. Mantém a relação com os modelos apenas localmente.
- `choice` exige pelo menos duas opções, embaralha com semente reproduzível
  e alterna a posição das candidatas por rotação até o número de opções.
  Inclui `none`, guarda confiança e probabilidades por rótulo. A referência
  e as identidades dos modelos ficam fora da chamada.
- `benchmark` usa por padrão revisões approved/corrected com 40 grafemas ou
  mais. A opção `consensus` usa referências provisórias em linhas inferred
  sem revisão, com maioria absoluta e pelo menos três modelos concordantes.
  Analise os dois grupos separadamente. Um consenso pode repetir um erro.
  Quando aplicável, altera um grafema em cada terço da linha por substituição,
  remoção e inserção. Testa também palavra ausente ou repetida, diacrítico,
  pontuação, troca de alfabeto e outra linha. Cada substituição disputa com o
  original em escolha cega. Duas substituições falsas testam a opção none.

A primeira execução paga cria o [esquema separado](../../ocr-jev-judge-v1.sql).
`jev_judge_runs` guarda a configuração, `jev_judge_candidates` a origem,
textos e hashes das imagens e `jev_judge_results` cada resultado final ou
erro. As views `jev_judge_scores` e `jev_judge_choices` separam os formatos.
A coluna JSON `result` inclui uso de tokens e custo quando fornecidos.
A chave de cache inclui linha, modo, imagens, conteúdo enviado, modelo e
versões. Incremente `judge::version` ao mudar perguntas ou perturbações.
Repetir a seleção pula sucessos e avança para as próximas pendências.
Numa retomada parcial, resultados anteriores da linha são copiados com
`cached=true`, sem somar o custo novamente. Cada relatório abrange seu run.

Em `scores.substitution`, `mean_delta` é a diferença média entre
`exact_match` original e adulterado, com peso igual por linha. `delta_ci95`
usa mil reamostragens por linha, quando há pelo menos duas. `wins` contabiliza
vitórias estritas do original. `ties` contabiliza empates. Os limiares
consideram positiva a aceitação de uma transcrição. Um falso positivo aceita
a variante incorreta. Os grupos incluem comprimento, alfabeto e posição.
`shared_error` reúne candidatas de pelo menos dois modelos divergentes da
revisão humana. A estabilidade de escolha compara o texto escolhido após
desfazer as permutações. Os controles detectam limitações do juiz e ainda
exigem validação humana antes de definir cortes para treino.

### Testar o consenso ponderado do exportador

Use o manifesto de uma exportação existente ou gere uma seleção atual sem
criar TIFF ou LSTMF. O modo `judge` do exportador abre o banco para leitura
e escreve JSONL em stdout. Reutiliza a seleção de bundles, a validação de
texto e a conferência das imagens. A seleção é anterior à divisão em bundles,
portanto também pode incluir amostras que ficariam para o próximo bundle.

```sh
work=$(mktemp -d)
.venv/bin/python export_training.py --mode judge --volume PL180 \
    --min-consensus-score 3 --exclude-conflicts --filter-unicharset ./unicharset \
    > "$work/selection.jsonl"
./tools/ocr/cli/jev-judge.cpp --mode score --training-manifest "$work/selection.jsonl" \
    --pending --limit 10 --dry-run
./tools/ocr/cli/jev-judge.cpp --mode benchmark --training-manifest "$work/selection.jsonl" \
    --min-length 80 --limit 3 --dry-run
```

Para autorizar chamadas pagas, troque `--dry-run` por `--evaluate`.
O modo score consulta só o texto selecionado. O benchmark usa esse texto
como referência provisória e gera variantes. O manifesto substitui
`--reference` e não se aplica a choice. O juiz verifica o SHA-256 da imagem,
descarta linhas com revisão superveniente e mantém os filtros de linha única.
Um manifesto antigo representa os votos na época da exportação. Gere outro
para considerar inferências recentes.

O exportador agrupa pelo texto exato e hash em todo o histórico. Cada nome
de modelo distinto soma dois pontos se tiver provedor Tesseract naquele
grupo e um ponto nos demais casos. A entrada pelo manifesto exige pelo menos
três pontos e exclui revisões manuais. Modelos e pontuação ficam no histórico
local e no JSONL, fora da requisição ao juiz. No modo benchmark o relatório
mede preferência pelo consenso diante de alterações artificiais. Uma
divergência pode indicar erro na própria referência.
