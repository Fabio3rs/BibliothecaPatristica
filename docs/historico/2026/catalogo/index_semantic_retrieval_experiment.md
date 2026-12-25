# Experimento vetorial de referências de índices

Implementação: `scripts/benchmark_index_retrieval.py`, com lógica em
`tools/indexing/semantic_retrieval_experiment.py`. Não integra os resolvedores,
não promove referências e não chama Codex, Jev ou modelos generativos.

## Dados e gabarito

O banco `data/alphabetical_indices.db` é aberto com `mode=ro` e `query_only=ON`.
São lidas `alphabetical_refs`, `alphabetical_entries` e `alphabetical_sections`.
Somente ocorrências `resolved` com arquivos existentes entram na seleção.
Número físico identifica o arquivo; nunca é usado para inferir a página editorial.

Na inspeção inicial de 2026-11-04 havia 1.042 referências resolvidas, sendo
1.007 com validação anterior Jev e 35 com evidências do localizador em PL204.
Essa é uma fotografia, não uma contagem fixa nem prova de revisão humana.
PL204 contém principalmente títulos de obras: serve de controle inicial,
mas não representa sozinho os conceitos dos índices analíticos.

Por padrão, referências com aprovação anterior do Jev ficam excluídas.
`--include-jev-labels` permite utilizá-las explicitamente como **rótulos
operacionais preexistentes**, com estratos separados no relatório. Nenhum
modelo declara automaticamente a correção durante este experimento. As
métricas medem concordância com o gabarito congelado; não certificam que uma
associação antiga do banco esteja correta. Para um conjunto de alta confiança,
selecione os `--ref-id` cuja origem e destino já foram revisados editorialmente.

A unidade de consulta é `entry_key`: reúne **todas** as ocorrências resolvidas
e elegíveis da entrada, inclusive quando `--ref-id` seleciona apenas uma delas.
Não se unem entradas diferentes por terem o mesmo texto: `Ejus libri` pode
referir-se a autores distintos. Referências numéricas sem lema alfabético não
são conceitos e ficam excluídas. Lemas dependentes de contexto são preservados,
sem completar o sujeito por inferência.

O schema canônico possui um `target_file` por ocorrência. Não expanda intervalos
para páginas físicas por aproximação. Referências `editorial_range` são excluídas
até existir uma lista exaustiva de destinos verificados; o primeiro arquivo não
vale como gabarito de todo o intervalo. Várias ocorrências verificadas de uma
entrada são conservadas como múltiplos positivos. Ocorrências pendentes não
viram rótulos negativos.

Se uma ocorrência já resolvida da entrada precisar ser excluída por intervalo,
evidência ausente, mudança de OCR ou política de rótulos, a entrada inteira
fica fora da amostra. Assim, não avaliamos um conjunto truncado de positivos
como se fosse completo.

Cada amostra registra IDs das referências, textos originais, arquivo de origem,
evidências existentes, hash do registro e hashes dos OCRs positivos. Uma mudança
do OCR cujo hash já estava registrado pelo Jev exclui a referência. A retomada
por `--sample-manifest` exige a integridade do manifesto e dos OCRs positivos.

## Isolamento e reutilização

Banco experimental padrão: `data/index_retrieval/experiments.sqlite`.
Tabelas: `retrieval_meta`, `runs`, `artifacts`, `embeddings`, `http_batches`.
Usa `journal_mode=WAL`, `busy_timeout=30000`, `synchronous=NORMAL` e commits
curtos. Um único coordenador grava o cache; não há um processo por página.
Recusa o banco de origem como destino e recusa bancos existentes de outro tipo.
WAL requer armazenamento local, não filesystem de rede compartilhado.

Reaproveitados:

- `scripts/playgrounds/embedding_playground.py`: modelo, endpoint e
  `get_detailed_instruct` já utilizados no projeto.
- `tools/generate_ocr_embeddings.py`: descoberta canônica de OCRs, com detecção
  de ambiguidade entre arquivos físicos.
- `tools/ocr_xml_utils.py` e `tools/ocr_embedding_ir.py`: parsing e limpeza.
- `tools/resumo_embedding_utils.py`: escolha do resumo de página existente.

O cliente experimental acrescenta dimensões, `truncate:false`, validação dos
vetores e digest do modelo. O helper HTTP antigo não oferecia esses controles;
ele e os experimentos antigos permanecem inalterados.

## Representações e consultas

1. `page`: todos os blocos impressos do OCR, inclusive cabeçalhos e aparato, na
   ordem do arquivo. XML/bbox e notas geradas fora dos blocos não entram.
2. `chunks`: janelas de **250 tokens Qwen**, overlap de 50 tokens. Tokenização
   com offsets reais; não usa a aproximação palavra=token. Tamanho e overlap
   são configuráveis. Agora, por padrão, cada janela fica dentro de um bloco
   OCR (`--chunk-boundaries block`); `--chunk-boundaries page` conserva a
   estratégia antiga de janelas atravessando blocos. Fragmentos podem ser
   menores que 250 tokens; ainda não há ICU nem agrupamento de sentenças.
3. `summary`, opcional: resumo de página já existente. Não gera novos resumos.

Cada modalidade é avaliada com o lema literal e com:

```text
Instruct: Retrieve passages discussing the subject of this historical patristic index entry, including semantic equivalents and paraphrases across Latin and Greek.
Query: De Incarnationis mysterio
```

A instrução é somente da consulta. Documento e chunk vão sem instrução, IDs,
números de referência anexados ou metadados de destino. O título impresso no
próprio OCR é mantido. São registrados hash do tokenizer e os spans dos chunks.

O tokenizer Qwen é carregado localmente. `--download-tokenizer` autoriza baixar
somente os arquivos do tokenizer pelo Hugging Face. Não instala dependências,
não baixa pesos, não inicia o Ollama e não executa `ollama pull`.
Dependências já presentes: requests, numpy, transformers e tokenizers.

O cliente envia `input: [texto1, texto2, ...]` ao `/api/embed`. `--batch-size 8`
controla os lotes nativos do Ollama; aumente conforme VRAM e tamanho dos textos.
Não há requisições Python simultâneas por padrão. São verificados cardinalidade,
modelo, dimensões, valores finitos e norma diferente de zero; aplica-se
normalização L2 antes do cosseno. Entrada longa demais falha explicitamente,
sem truncamento silencioso. `--num-ctx 32768` é enviado em `options`.

O cache persistente é endereçado pelo texto exato, modelo, digest obtido em
`/api/tags`, endpoint, dimensões, parâmetros e versão. Uma alteração da instrução
muda o texto da consulta e sua chave. Seeds, pools e experimentos novos
reutilizam os mesmos vetores. Cada batch concluído é gravado imediatamente.
Há retries limitados para falhas de transporte e 429/5xx, com backoff limitado.

## Candidatos e interpretação das métricas

Na modalidade `sampled`, cada consulta contém:

- todos os arquivos positivos conhecidos;
- 50 arquivos aleatórios, sem reposição, do mesmo volume;
- vizinhos físicos até ±2 de cada positivo;
- até 5 candidatos difíceis, escolhidos pelo cosseno da consulta instruct com
  página inteira em um pool adicional de até 100 arquivos aleatórios.

O pool difícil exclui positivos e candidatos já selecionados. Os números são
configuráveis; volumes menores usam os arquivos disponíveis e registram a
quantidade real. Um vizinho também pode fazer parte dos 50 aleatórios. A mesma
lista final é utilizada em todas as variantes e nas duas consultas.

Os difíceis são **distratores sem julgamento**, não negativos semânticos
certificados. A mineração por página inteira/instruct condiciona a dificuldade
da amostra; a busca no volume completo remove esse efeito de seleção. Páginas
de índice permanecem no universo e podem ser concorrentes fortes por repetirem
o lema. Isso é registrado no ranking, sem esconder esses resultados.

Para chunks, o score da página é o maior cosseno de seus chunks. Distância
reportada = `1 - cosseno`. Empates são ordenados pelo caminho para reprodutibilidade.

- Recall@1/5/10: proporção de **todos** os positivos conhecidos presentes no top-k.
- Hit@1/5/10: pelo menos um positivo no top-k, separado do Recall.
- MRR: média do inverso do rank do primeiro positivo.
- Ranks individuais e do último positivo; margens do melhor e do pior positivo
  em relação ao melhor distrator.
- Estratos por volume, origem do rótulo e presença literal normalizada do lema.

Ausência literal não comprova equivalência semântica nem sua ausência. O teste
não utiliza um LLM como juiz. Uma página não citada com score alto pode ser
semanticamente pertinente; a métrica avalia a recuperação da referência
editorial específica.

## Comandos

Inspecionar duas consultas da amostra temática, sem Ollama nem download de
tokenizer (mantém explícita a origem anterior Jev). Nesta preparação os
distratores difíceis estão desabilitados para congelar candidatos offline:

```bash
python scripts/benchmark_index_retrieval.py \
  --volume PG069 --section-kind analytic_subject --include-jev-labels \
  --ref-id 818704 --ref-id 818732 \
  --sample-size 2 --seed 42 --hard-negatives 0 --no-api \
  --out data/index_retrieval/tematicos_preflight_v2
```

Esses IDs correspondem a `Pacis et concordiæ commendatio` e
`typus Ecclesiæ ex gentibus collectæ`. O segundo conserva dois destinos
resolvidos (818732 e 818733). O antigo 818408 (`De Incarnationis mysterio`)
agora é excluído porque sua entrada conserva `301 et seq.`. São candidatos
de experimento com aprovação anterior Jev, **não um novo gabarito humano**.
Abra `sample.json` para conferir as evidências antes de interpretar precisão.

Executar o baseline de janelas por página, com os mesmos candidatos congelados:

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/tematicos_preflight_v2/sample.json \
  --candidate-manifest data/index_retrieval/tematicos_preflight_v2/candidate_manifest.json \
  --chunk-boundaries page \
  --model qwen3-embedding:8b --dimensions 4096 \
  --batch-size 8 --chunk-tokens 250 --overlap-tokens 50 \
  --download-tokenizer \
  --experiment-db data/index_retrieval/experiments.sqlite \
  --verbose --out data/index_retrieval/tematicos_baseline_v2
```

Alternativa sem rótulos Jev: omita `--include-jev-labels`, filtre `--volume PL204`
e use `--sample-size 20`. A amostra é reproduzível, mas principalmente bibliográfica.
Para mais conceitos analíticos, retire os `--ref-id` e use `--sample-size 20`.
`--volume` e `--section-kind` são repetíveis; sem volume explícito, só serão
lidos os volumes selecionados na amostra, não o corpus inteiro.

Busca real contra **todos os arquivos físicos do mesmo volume**, conservando
exatamente os mesmos positivos e reutilizando o cache:

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/tematicos_preflight_v2/sample.json \
  --scope volume --model qwen3-embedding:8b --dimensions 4096 \
  --batch-size 8 --download-tokenizer --verbose \
  --experiment-db data/index_retrieval/experiments.sqlite \
  --out data/index_retrieval/tematicos_volume_001
```

Para resumos: acrescente `--variants page chunks summary --summaries-db
data/patristica_resumos.db`. A associação exige volume, número físico e nome
de arquivo existentes. Se faltar resumo de qualquer candidato, essa variante
não é pontuada para aquela consulta: remover os candidatos prejudicaria a
comparabilidade. Os resumos legados não possuem necessariamente um hash
verificável do OCR que os originou; essa limitação fica registrada.

## Artefatos e retomada

Cada `--out` deve ser um diretório novo, para preservar resultados anteriores:

- `config.json`, `embedding_config.json`: parâmetros, modelo/digest e tokenizer;
- `sample.json`: gabarito congelado, IDs, evidências e hashes;
- `sources.json`, `summaries.json`: inventários e hashes;
- `candidate_plan.json`: candidatos base, pool e scores da mineração;
- `candidate_manifest.json`: seleção final congelada, hashes de consulta,
  OCRs e textos; reutilizável com `--candidate-manifest`;
- `label_audit.json`: pendências do gabarito, trechos literais de contexto
  encontrados nos arquivos de origem, hashes e estado de revisão humana;
- `results.json`, `rankings.csv`: todos os ranks, scores, distâncias e snippets;
- `metrics.csv`, `summary.json`, `report.md`: agregações e acertos/falhas por consulta.

O SQLite experimental também guarda amostra, configurações, fontes, candidatos,
spans/hashes dos chunks, resultados e metadados dos lotes HTTP. Interrupções
preservam batches concluídos e resultados das consultas terminadas. Reexecute
com o mesmo `--sample-manifest`, mesmo banco experimental e outro `--out`;
textos idênticos não exigem reinferência. `--no-api` não calcula métricas nem
escolhe os difíceis por embeddings: registra essa etapa como pendente.

## Validação e limites

Testes unitários usam corpus e vetores sintéticos: não são medição de qualidade
do Qwen. O teste de loopback HTTP deve rodar no Native Lab MCP:

```bash
python -m pytest tests/test_index_retrieval_experiment.py -q
python -m pytest tests/test_index_retrieval_loopback.py -q
```

Resultado inicial: 24 testes novos do experimento e 18 regressões dos helpers
existentes passaram (42 no total); mais 1 teste HTTP real em loopback no Native
Lab MCP passou. Total: 43 testes, sem inferência real. Foram cobertos cache entre
execuções, mudança de digest do modelo, batching, WAL, entrada longa sem
truncamento solicitado, respostas inválidas, retries, múltiplos positivos,
manifesto alterado, consultas homônimas separadas e proteção do banco de origem.

Foi preparado offline um controle de três títulos doutrinários de PL204,
com 774 arquivos no inventário local, e três conceitos analíticos de PG069,
com quatro arquivos positivos e 752 arquivos no inventário. Nenhum embedding real foi inferido nesta
validação: `localhost:11434/api/tags` retornou conexão recusada no Native Lab.
Posteriormente o usuário executou o Qwen, com resultados em
`data/index_retrieval/tematicos_qwen_001`. O principal limite metodológico é a
qualidade dos rótulos preexistentes e a ausência de julgamento exaustivo dos
distratores, além de erros de OCR, consultas pronominais e títulos fáceis.

## Ajustes anteriores ao ICU — 2026-11-04

Preparação versionada como `retrieval-preparation-v2`, implementada também em
`tools/indexing/retrieval_preparation.py`. O formato SQLite/cache continua v1;
nenhum vetor é apagado ou invalidado apenas pela mudança do preparador. Texto
idêntico com os mesmos parâmetros de embedding reaproveita a chave anterior.

Motivos e comportamento:

- Uma página contendo apenas `[ilegivel]` havia ficado em primeiro lugar para
  uma consulta. Agora páginas vazias, com apenas placeholders conhecidos ou
  sem letras ficam fora dos candidatos; não há tamanho mínimo que descarte
  palavras curtas, grego ou siríaco. Se isso atingir um positivo, a execução
  falha explicitamente, sem diminuir o denominador. Blocos de placeholders e
  cabeçalhos/rodapés exclusivamente numéricos são omitidos; material numérico
  em outros tipos de bloco permanece, inclusive tabelas.
- O filtro de intervalos também inspeciona `entry_raw` e `ref_raw`, procurando
  `et seq.`, `et seqq.`, `sq.`, `sqq.` e `ff.` após número. A exclusão é
  conservadora e atinge o conceito inteiro. Manifestos antigos passam pela
  mesma auditoria; o original fica intacto e as exclusões são registradas no
  novo diretório. Não se inventam páginas seguintes.
- A extração guarda todos os blocos, inclusive os excluídos, com ordem, tipo,
  script, texto de origem decodificado, texto estrutural, texto para embedding,
  hashes e transformações. Os offsets são caracteres Python, não bytes XML.
  Os spans `equal` do mapeamento são exatos; `replace`/`insert`/`delete` guardam
  regiões da transformação, sem fingir alinhamento caractere a caractere.
  Não são usadas coordenadas bbox para recortes ou localização.
- `sources.json` conserva essas evidências. Cada chunk registra seus spans
  nos blocos, quantidade de caracteres/tokens e espaço de coordenadas.
  Os rankings registram número e tamanhos das unidades de cada página, para
  auditar o efeito de tomar o máximo de muitos scores. Só texto vai ao Ollama:
  nenhuma tag, atributo, ID ou texto de auditoria é acrescentado ao documento.
- `--include-context` acrescenta as consultas `contextual` e
  `contextual_instruct` quando existe `context_raw` no snapshot, mantendo as
  duas consultas originais. Não usa `entry_raw` com os números de destino nem
  infere antecedentes. Ausência de contexto fica no resumo. Contexto legado
  ainda requer revisão, assim como os próprios rótulos.
- `--candidate-manifest` verifica hashes, positivos, volume, universo e
  integridade antes de reutilizar a seleção final; dispensa nova mineração de
  difíceis. Alterar fonte ou filtros exige outro manifesto. Não reutilize um
  manifesto `sampled` em `--scope volume`. Manifestos parciais, produzidos antes
  de terminar a mineração de todas as consultas, não bastam para reproduzir
  a amostra inteira. `--no-api` só congela seleções cuja mineração não esteja
  pendente (por exemplo, `--hard-negatives 0` ou volume inteiro).

Para comparar cortes, repita o comando do baseline com o mesmo `sample.json`
e `candidate_manifest.json`, outro `--out` e `--chunk-boundaries block`.
Isso mede a fronteira por bloco sem introduzir ICU ou outra inferência para
segmentação. As duas opções usam a preparação v2; comparar diretamente com
resultados antigos também altera filtros e universo de candidatos.

Limitações remanescentes: os rótulos não se tornam humanos pela auditoria
mecânica; a consulta `typus Ecclesiæ...` perdeu o antecedente Rachel no DB;
positivos não resolvidos continuam desconhecidos; snippets de origem ajudam a
revisão, mas não comprovam relevância do destino. Nenhuma correção é aplicada
ao SQLite principal. O teste inicial de três consultas não permite concluir
qual estratégia de segmentação ou modelo é melhor.

Validação desta revisão: 38 testes do experimento + 18 regressões dos helpers
(56 passaram), mais 1 teste de HTTP em loopback no Native Lab (57 no total).
O teste HTTP confirma que o payload recebe `Incarnatio & fides.`, sem XML,
bbox ou metadados gerados, e que o segundo envio usa o cache.

Preparação real, somente offline: `data/index_retrieval/pre_icu_audit_002/`.
Foram inventariadas 752 páginas de PG069: seis vazias e uma contendo apenas
placeholder ficaram fora do universo utilizável. A consulta `301 et seq.` foi
excluída; duas permaneceram, com 60 e 55 candidatos congelados, respectivamente,
sem mineração de difíceis nesta rodada (`--hard-negatives 0`). Há trechos das
fontes das três consultas em `label_audit.json`; nenhum destino foi promovido
a gabarito humano. Foram feitas zero chamadas reais de embedding ou LLM.

Comando histórico do baseline (preparação v2; para o código atual, use a
atualização explícita de manifestos descrita na seção de limpeza XML abaixo):

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/pre_icu_audit_002/sample.json \
  --candidate-manifest data/index_retrieval/pre_icu_audit_002/candidate_manifest.json \
  --chunk-boundaries page \
  --model qwen3-embedding:8b --dimensions 4096 --batch-size 8 \
  --verbose --out data/index_retrieval/pre_icu_baseline_001
```

Para a comparação por bloco, troque `page` por `block` e use outro `--out`.
Esses comandos medem os rótulos operacionais existentes; a revisão de contexto
e de destinos ainda é necessária antes de tratar o conjunto como benchmark
de alta confiança.

Fontes primárias consultadas:

- [Qwen3-Embedding-8B: instrução, dimensões e contexto](https://huggingface.co/Qwen/Qwen3-Embedding-8B).
- [Ollama /api/embed: batches, dimensions e truncate](https://docs.ollama.com/api/embed).
- [SQLite WAL: concorrência e restrições](https://sqlite.org/wal.html).

## Limpeza XML para recuperação — 2026-11-04

Preparador `retrieval-preparation-v3`, política padrão `--text-cleaning xml-v1`.
A mudança fica restrita ao experimento de recuperação. Não altera os OCRs,
o banco principal, os resolvedores nem o texto usado pelo Jev.

Motivo: na comparação por blocos, algumas páginas foram pontuadas pelo chunk
`A`, `C` ou por um cabeçalho, em vez do conteúdo substantivo. Isso afeta
especialmente a agregação pelo maior score de qualquer chunk da página.
O objetivo da limpeza é melhorar a seleção de candidatos para análise
posterior; uma página correta não precisa ocupar o primeiro lugar.

Regras implementadas, reutilizando o parser e helpers de `ocr_embedding_ir.py`:

- Omite letras marginais isoladas A/B/C/D (também Α/Β/Γ/Δ e sequências
  separadas), apenas em blocos dos tipos marginais conhecidos. Omite também
  localizadores numéricos/romanos isolados nesses blocos. Não remove letras
  nem números dentro de frases, notas ou referências substantivas.
- Omite cabeçalhos corridos de até 240 caracteres cujo fingerprint aparece
  em pelo menos três páginas do volume. O helper existente normaliza caixa,
  pontuação e números arábicos e conta cabeçalhos/rodapés por página; a
  exclusão nova aplica-se somente aos cabeçalhos. Títulos argumentativos
  reconhecidos (`QUÆSTIO`, `RESPONSIO` etc.) ficam preservados.
- Mantém cabeçalhos únicos, corpo, aparato, notas e material numérico em
  tabelas. Conserva os filtros anteriores de páginas vazias/placeholders e
  cabeçalhos/rodapés exclusivamente numéricos. Não usa bbox nem tamanho
  mínimo global de chunk para decidir o que apagar.
- `--text-cleaning legacy-v2` permite repetir a preparação anterior para
  comparação. O cache continua v1: textos idênticos mantêm seus embeddings;
  páginas inteiras cujo texto mudou precisam de novo vetor.

`cleaning.json` registra contagens e eventos por volume, arquivo físico,
bloco, tipo, motivo, hash e trecho. `sources.json` conserva os textos dos
blocos excluídos e seus mapeamentos. Nada é apagado da fonte.

Uma troca de limpeza muda os hashes preparados. Para preservar exatamente a
seleção anterior, `--refresh-candidate-texts` aceita um manifesto v2/v3,
verifica os hashes dos OCRs originais, consultas e positivos, e atualiza
somente os hashes preparados. `candidate_plan.json` registra os hashes antes
e depois e o hash do manifesto anterior. Se qualquer página congelada ficar
vazia/excluída, a execução falha; não reduz silenciosamente os candidatos.
O novo `candidate_manifest.json` volta a poder ser usado sem essa opção.

Preparação offline realizada:

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/pre_icu_audit_002/sample.json \
  --candidate-manifest data/index_retrieval/pre_icu_audit_002/candidate_manifest.json \
  --refresh-candidate-texts --text-cleaning xml-v1 --no-api \
  --out data/index_retrieval/xml_clean_preflight_002
```

Resultado: 752 páginas PG069 inventariadas; 2.751 blocos de letras marginais,
cinco localizadores marginais numéricos/romanos e 617 cabeçalhos repetidos
omitidos, além dos filtros anteriores. A seleção continua com os mesmos
60 e 55 candidatos e todos os destinos conhecidos (81, 108 e 96). Foram
renovados hashes de 107 páginas candidatas distintas. Zero inferências.

Comando para medir os novos chunks mantendo os mesmos candidatos e cache:

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/xml_clean_preflight_002/sample.json \
  --candidate-manifest data/index_retrieval/xml_clean_preflight_002/candidate_manifest.json \
  --text-cleaning xml-v1 --chunk-boundaries block --variants chunks \
  --model qwen3-embedding:8b --dimensions 4096 --batch-size 8 \
  --experiment-db data/index_retrieval/experiments.sqlite \
  --verbose --out data/index_retrieval/xml_clean_blocks_001
```

Os chunks substantivos já existentes podem ser reaproveitados do cache.
Para incluir a comparação de página inteira, use `--variants page chunks`
em outro diretório de saída. Isso exigirá embeddings para páginas alteradas.

Validação: 96 testes locais passaram, mais um teste HTTP real em loopback no
Native Lab. Este confirma que XML, metadados, `A` e `IV` marginais não chegam
ao payload, enquanto `Incarnatio & fides.` chega íntegro e é cacheado. Há
regressões para letras em frases, notas, palavras marginais, títulos únicos,
repetição, preservação dos candidatos e rejeição de OCRs modificados.

Limitações: a confiabilidade depende dos tipos atribuídos no XML. Marcadores
misturados ao corpo não são apagados automaticamente; títulos únicos como
`IN PSALMUM XVI.` na página 473 permanecem e ainda podem vencer um máximo de
chunks. A repetição é uma heurística auditável, não uma prova editorial.
Não foi medida melhora de ranking nesta preparação. Os dois conceitos
continuam com rótulos anteriores do Jev e sem revisão humana; a amostra é
insuficiente para conclusões gerais. ICU e formatação Markdown não foram
introduzidos nesta comparação.

### Resultado observado de `xml_clean_blocks_001`

Execução do usuário `7f4cb784515944d395d0ced42b3eb792`, comparada offline com
`pre_icu_blocks_001`. A seleção continua com 60/55 candidatos. Foram 2.273
reaproveitamentos de vetores e nenhuma chamada nova: a limpeza suprimiu
unidades, mantendo os textos dos chunks restantes. Isso não indica cache
obsoleto; os rankings foram recalculados sobre as unidades remanescentes.

| Conceito / página física | Original antes → depois | Instruct antes → depois |
|---|---:|---:|
| typus Ecclesiæ… / 81 | 2 → 47 | 22 → 22 |
| typus Ecclesiæ… / 108 | 48 → 14 | 2 → 2 |
| Pacis et concordiæ… / 96 | 34 → 44 | 16 → 16 |

Na consulta original, os antigos chunks vencedores dos positivos eram,
respectivamente, `GLAPHYRORUM IN GENESIM LIB. III.`, `C` e `A`. A perda de MRR
não demonstra perda de conteúdo substantivo: esses scores eram sustentados
por unidades inadequadas à avaliação temática. Os vencedores instruct dos
positivos são trechos do corpo e permaneceram iguais.

Para a peneira com instruct: top 20 tem Hit=100%, Recall macro=75% e recupera
todos os destinos de uma das duas consultas. Top 30 recupera todos os três
destinos conhecidos das duas consultas. Isso reduz 60/55 candidatos para
30 por consulta (50%/45,5% de redução), mas não mede o volume inteiro. A posição
máxima observada, 22, não deve ser usada para ajustar um corte a esta amostra.
Não houve melhora dessas métricas sobre o experimento anterior por blocos.

Ruído residual confirmado: `LIBER IV.` (tipo `texto_principal`) ocupa o topo
da consulta original typus, e `•` (tipo `nota_marginal`) ocupa o segundo lugar.
O filtro anterior preserva blocos sem letras para não perder tabelas; por
isso também deixou passar esse símbolo. Títulos únicos `IN PSALMUM XVI.` e
`IN PSALMUM XV.` continuam liderando a consulta original Pacis. Próximos
ajustes candidatos: excluir símbolos marginais sem conteúdo alfanumérico;
avaliar títulos como contexto do corpo adjacente em vez de chunks autônomos;
expor Recall/Hit@20/30 nos relatórios. São propostas, ainda não implementadas
nesta análise. Não aplicar corte global por comprimento: pode excluir
conteúdo curto legítimo. Antes de generalizar, revisar os destinos e contexto
das consultas e medir a recuperação no volume inteiro.

### Ajustes seguintes: símbolos e contexto de títulos

Implementados no preparador `retrieval-preparation-v4`, sem integração aos
resolvedores ou mutação do SQLite principal. Motivo: o ranking anterior ainda
premiava `•` e títulos isolados como `LIBER IV.`. São dois controles separados:

- `--text-cleaning xml-v2` (novo padrão) acrescenta à política xml-v1 a
  exclusão de blocos marginais sem nenhum caractere alfanumérico. A regra não
  apaga símbolos dentro de frases, notas ou aparato, nem números de tabelas.
  `xml-v1` e `legacy-v2` continuam disponíveis para comparação.
- `--chunk-boundaries block-context` une títulos curtos ao próximo bloco de
  corpo antes da tokenização. `block` continua sendo o padrão anterior.
  São reconhecidos cabeçalhos/títulos XML com até 160 caracteres e padrões
  restritos no corpo (`LIBER IV.`, `PSALMUS VIII.`, `IN PSALMUM XVI.`,
  `CAPUT`/`CAPITULUM` com número). Não classifica qualquer frase curta como
  título. A extensão é uma heurística experimental, não uma leitura editorial.

A união ocorre entre blocos consecutivos retidos da mesma página; pode pular
apenas blocos já excluídos pela limpeza. Não atravessa notas/aparato ou scripts
explicitamente diferentes. Ausência de script não é prova de compatibilidade,
mas permite a união pela adjacência. Títulos consecutivos podem acompanhar o
mesmo corpo. O título aparece uma vez, na sequência original; não é repetido
em todos os chunks. O tokenizer Qwen continua aplicando o limite de 250 tokens
e overlap de 50 ao grupo, preservando spans e offsets no texto limpo.

`block_groups.json` registra blocos, intervalos e decisão `attached`,
`unattached` ou `none`, inclusive em `--no-api`. Os chunks registram o grupo,
os spans de origem e `token_offset_space=block_group` quando apropriado.
Títulos sem união segura permanecem unidades auditáveis: não se eliminam
páginas do ranking por causa de uma heurística de agrupamento.

As métricas JSON/CSV/Markdown agora incluem Recall e Hit em 1/5/10/20/30,
`AllGold@k` (proporção de consultas com todos os destinos conhecidos retidos)
e `CandidateFraction@k` (fração de páginas candidatas retida, limitada a 1).
São médias por consulta. O relatório destaca top 20/30; não declara uma
consulta fracassada apenas porque seu primeiro positivo ficou além do top 10.

Preparação real executada sem inferência:

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/xml_clean_preflight_002/sample.json \
  --candidate-manifest data/index_retrieval/xml_clean_preflight_002/candidate_manifest.json \
  --refresh-candidate-texts --text-cleaning xml-v2 \
  --chunk-boundaries block-context --variants chunks --no-api \
  --out data/index_retrieval/xml_context_preflight_001
```

O novo manifesto conserva os mesmos 60/55 candidatos e todos os positivos.
Somente uma página candidata mudou o texto limpo: a remoção de `•` na página
582. Nas páginas candidatas distintas há seis grupos com títulos unidos, 24
títulos sem união segura e 705 grupos restantes. A página 411 une `LIBER IV.`
ao corpo latino seguinte. Os títulos `IN PSALMUM XV.`/`XVI.` permanecem
`unattached`, pois o corpo imediatamente seguinte está em outro script;
podem continuar vencendo por max-score. Esta política conservadora é uma
limitação explícita do teste, não uma correção completa da estrutura editorial.

Para executar a nova comparação:

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/xml_context_preflight_001/sample.json \
  --candidate-manifest data/index_retrieval/xml_context_preflight_001/candidate_manifest.json \
  --text-cleaning xml-v2 --chunk-boundaries block-context --variants chunks \
  --model qwen3-embedding:8b --dimensions 4096 --batch-size 8 \
  --experiment-db data/index_retrieval/experiments.sqlite \
  --verbose --out data/index_retrieval/xml_context_blocks_001
```

Para isolar a remoção de símbolos do agrupamento, use os mesmos manifestos,
`--chunk-boundaries block` e outro `--out`. Textos iguais reutilizam o cache;
grupos novos exigem vetores novos. Não há mudança de modelo ou instrução.
Os manifestos v2/v3 exigem `--refresh-candidate-texts` para migração explícita;
os novos manifestos verificam normalmente os hashes e não precisam da flag.

Validação: 112 testes locais e um teste HTTP em loopback no Native Lab,
todos aprovados. Cobrem símbolos, preservação de notas/tabelas, contexto,
barreiras por script/notas, títulos órfãos, limites de tokens, spans,
métricas com vários positivos, migração de manifestos e preparação sem API.
O teste HTTP confirma `LIBER IV.\n\nIncarnatio & fides.` como uma unidade,
sem XML nem marcadores marginais. Nenhum embedding real foi solicitado nesta
implementação. Os resultados de ranking deverão ser medidos pelo usuário.

### Resultado de `xml_context_blocks_001`

Execução do usuário `adeb0e0593ac450a8a4614a97cf03c1d`: seis textos novos,
duas chamadas de embedding e 2.260 reaproveitamentos. Comparação nos mesmos
60/55 candidatos: os ranks instruct dos positivos permaneceram 2 e 22
(typus Ecclesiæ) e 16 (Pacis et concordiæ). Recall macro@20=0,75,
Hit@20=1, AllGold@20=0,5; no top 30 os três indicadores chegam a 1.
O corte de 30 retém em média 52,27% dos candidatos, reduzindo 47,73%.

Na consulta original, os ranks passaram de 14/47 para 11/46 em typus e
permaneceram em 44 para Pacis. O MRR subiu de 0,04708 para 0,05682;
Recall@30 permanece 0,25. `LIBER IV.` deixou de vencer isoladamente, mas
cabeçalhos não unidos continuam no topo (`IN PSALMUM LXXXVIII.` e
`IN PSALMUM XVI.`). A limpeza corrigiu unidades espúrias; não trouxe ganho
mensurável de recuperação instruct nesta amostra.

Próximo teste: manter as duas consultas e expandir para todo PG069, sem
reutilizar o manifesto de candidatos sampled. O inventário atual tem 745
páginas utilizáveis (752 menos sete exclusões). Não se pode extrapolar o
Recall@30 obtido entre 55/60 candidatos para esse universo. O cache existente
continua aproveitável, mas novas páginas exigirão mais embeddings.

```bash
python scripts/benchmark_index_retrieval.py \
  --sample-manifest data/index_retrieval/xml_context_preflight_001/sample.json \
  --scope volume \
  --text-cleaning xml-v2 --chunk-boundaries block-context --variants chunks \
  --model qwen3-embedding:8b --dimensions 4096 --batch-size 16 \
  --experiment-db data/index_retrieval/experiments.sqlite \
  --verbose --out data/index_retrieval/xml_context_volume_001
```

Esse teste ainda usa rótulos operacionais do Jev, sem revisão humana, e duas
consultas sem contexto editorial registrado. Antes de avaliar qualidade
geral ou promover a peneira à produção, ampliar a amostra revisada.

### Resultado do volume inteiro: `xml_context_volume_001`

Execução do usuário `4af4e1596350441bafe3084247224ca5`: 745 candidatos por
consulta, 12.276 textos novos, 768 chamadas e 16.522 cache hits. A segunda
consulta reutilizou os vetores de documentos da primeira. Não houve alteração
do modelo, instrução ou texto dos destinos em relação à amostra anterior;
os scores dos três positivos permaneceram iguais. A mudança foi a concorrência.

| Consulta / arquivo físico | Rank instruct na amostra | Rank instruct no volume | Rank original no volume |
|---|---:|---:|---:|
| typus Ecclesiæ… / 108 | 2 | 7 | 114 |
| typus Ecclesiæ… / 81 | 22 | 258 | 520 |
| Pacis et concordiæ… / 96 | 16 | 201 | 538 |

Top 30 instruct recupera um dos três destinos: Recall macro 25%, Hit 50%,
AllGold 0%. O recall macro não é a fração global de arquivos (1/3): a
primeira consulta recupera 1/2 e a segunda 0/1. Nem top 100 ou 200 acrescenta
destinos. Top 250 tem Recall macro 75% e AllGold 50%; top 300 recupera todos
os destinos conhecidos, retendo 40,27% do volume. Esses cortes foram apenas
calculados sobre rankings salvos, sem novas inferências. Não constituem
limiares calibrados para outras consultas.

Conclusão experimental: top 30 ainda não serve como filtro exclusivo para
recuperar as referências editoriais destes dois conceitos. A limpeza não
garantiu separação vetorial suficiente. O modo original continua afetado por
fragmentos (`TRADITIO CATHOLICA.`, `LIBER,`, `P`, `~`, `452`). Entretanto, os
primeiros resultados instruct são trechos substantivos aparentemente ligados
à Igreja dos gentios ou à paz/concordância; não podem ser classificados como
erros semânticos apenas por não serem os arquivos citados.

A auditoria de origem confirma um problema de consulta: na página física
743, o OCR traz `Rachel formosa` imediatamente antes de `typus Ecclesiæ ex
gentibus collectæ, 123, 124, 130, 184.`. A consulta usada omite Rachel;
uma variante contextual precisa registrar essa evidência, sem inserir
números de destino. Para `Pacis et concordiæ commendatio, 160.`, o trecho
de origem não fornece antecedente semelhante: não acrescentar personagens
ou episódio deduzidos do destino, pois contaminaria o teste.

Próximos passos propostos: revisar manualmente os três destinos e a leitura
do índice; testar a variante de Rachel com contexto documentado mantendo a
consulta original; avaliar restrição por obra/seção comprovada na origem,
independentemente das páginas gold. O cache do volume pode ser reutilizado
para novas consultas. Jev/Codex não recuperam, numa etapa de reranking, um
destino eliminado pela primeira seleção: prever fallback antes de usar a
peneira em produção. Nenhum desses passos foi executado automaticamente
nesta análise, e o banco principal permanece intacto.

### Auditoria da seleção de destinos da pipeline

Na consulta ao banco atual em 2026-11-04, há 1.042 referências com
`locator_status=resolved`: 1.007 têm marca de validação Jev e 35 têm evidência
`compact_locator.evidence` sem essa marca, todas em PL204. Esses números são
referências, não conceitos elegíveis nem páginas distintas. `load_labels`
aceita o segundo grupo como `locator_evidence`; a opção de incluir Jev
acrescenta o primeiro. A etiqueta `previous_jev` dá precedência à presença da
validação e não prova que o Jev descobriu o destino: pode coexistir com
localização anterior da pipeline. O formato atual não distingue, por si só,
autoria Codex de localização mecânica.

O experimento discutido usa manifesto congelado originado de seleção explícita
das referências 818408, 818704 e 818732 em PG069; não é uma amostra de todas as
resoluções da pipeline. A consulta com intervalo aberto foi excluída depois,
restando duas. `preflight_PL204_001/sample.json` já contém três consultas com
origem `locator_evidence`, incluindo `Liber contra hæreticos.`, `Liber de
commendatione fidei.` e `De sacramento altaris.`. PL204 é um `author_index`
com títulos de obras, portanto constitui outro estrato, não comprovação direta
da recuperação temática sem correspondência literal.

No estado inspecionado, PL020 e PL124 não têm seções importadas no banco
principal. Seus `semantic_payload.json` intermediários na execução
`alphabetical_cli_missing_20261104` têm, respectivamente, 1.238 e 7.987
referências sem arquivo de destino; não bastam como gabarito de localização.
Essa observação não julga eventuais outros artefatos ou execuções posteriores.
Nenhum dado da pipeline ou do banco principal foi alterado nesta auditoria.

### Correção da interpretação: auditoria visual de Rachel

A [auditoria de Rachel em PG069](../pg/pg069_rachel_editorial_audit.md) demonstrou
que os antigos destinos 81 e 108 confundiam cabeçalhos Migne com os números
internos citados pelo índice. As conclusões acima sobre dificuldade de
recuperar os destinos devem ser lidas como comparação com rótulos antigos,
não como avaliação correta de localização editorial. O verbete completo
também inclui `Rachel formosa`, ausente da consulta congelada.

O protótipo offline `scripts/benchmark_hybrid_index_retrieval.py` reaproveita
rankings salvos (`--run`), lê referências de origem do banco em modo somente
leitura e reserva até `--editorial-slots 10` de `--top-k 20` para candidatos
numéricos. Não faz inferência nem altera resoluções. Sem `--header-section`,
mantém a seleção semântica; com essa opção, assume explicitamente que a seção
usa a numeração dos cabeçalhos. Números compostos, página/linha e tomos não
são reduzidos automaticamente a páginas. Gabaritos só entram após a seleção.

Configuração, hashes das entradas, citações, cabeçalhos, resultados, resumo e
relatório são gravados num novo diretório `--out`. Não substitui os
localizadores da pipeline. A seção `PG069:alpha:analytic_subject:001` é
recusada como `--header-section`, pois sua declaração editorial contradiz
essa hipótese. O ensaio anterior `hybrid_pg069_001`, que recuperou todos os
rótulos antigos, recebeu `quality_audit.json`: o resultado reproduzia o erro
de numeração e não comprova melhora. Os artefatos originais foram preservados.

O auditor de sequências internas existente já reproduziu os marcadores de
Rachel em janelas locais, sem âncoras injetadas. O próximo passo é reaproveitar
essa lógica e as continuidades entre n e n+1, com escopo editorial explícito,
antes de avaliar uma peneira híbrida contra destinos revisados.
