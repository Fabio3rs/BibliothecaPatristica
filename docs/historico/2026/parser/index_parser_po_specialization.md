# Especialização experimental para Patrologia Orientalis

Implementada em 2026-11-05 em `tools/indexing/entry_parser_po.py`, versão
`po-literal-v1`. O inventário paralelo seleciona automaticamente `po-auto-v1`
para volumes PO. As chamadas diretas ao perfil genérico continuam disponíveis
para regressões e comparação histórica. Nenhum resolvedor de produção foi alterado.

## Perfis e decisões

| Perfil | Evidência para ativação | Comportamento |
| --- | --- | --- |
| `po-names-lines` | Título impresso `TABLE DES NOMS…` ou `TABLE DES MOTS…` | Segmenta nomes siríacos/gregos, continuações numéricas, subscritos, underscores, notas e grupos separados por ponto e vírgula |
| `po-names-lists` | `INDEX TO THE LETTERS…` | Segmenta nomes e listas com intervalos, preservando abreviações e qualificações |
| `po-biblical-leaders` | Título de tabela de citações bíblicas/escritura | Separa o locus bíblico do locator à direita do pontilhado |
| `excluded_contents` | Título de sumário analítico ou sumário do tomo | Preserva material como resíduo, sem tratar narrativas enumeradas como verbetes |
| `excluded_editorial` | Errata, addenda, corrigenda ou ordo rerum | Interrompe ownership, inclusive dentro de bloco |
| `unsupported_calendar` | Título calendárico/menológio ou tabela alfabética de matérias observada em PO010 | Preserva texto para perfil posterior, sem converter datas ou menológios em páginas |

Sem evidência de título ou contexto restrito, registra `ownership_not_established`.
O cadastro SQLite não basta para ativar uma gramática. Comentários automáticos
`<notas>` não são títulos nem provas de convenções editoriais. Os `bbox` não são usados.

### Continuidade e contexto de páginas

Linhas que começam por números, notas numéricas ou `cf.` numérico podem continuar
a unidade anterior no mesmo bloco. Nomes sem referência que terminam em vírgula
ou hífen podem continuar na linha seguinte. Não há junção automática entre blocos.
Uma linha numérica sem antecessor fica como resíduo.

Travessões preservam indicação explícita de repetição e um
`context_candidate_id` para o último nome independente no mesmo bloco. Letras
de seção reiniciam esse contexto; o vínculo exige revisão e não expande nomes,
livros bíblicos, capítulos ou referências omitidas. Ausência de pai é sinalizada.

PO015/294,296,298 repete o título da obra, sem o título do índice. O inventário
lê somente os vizinhos imediatos, únicos e da mesma série de basename. Guarda
caminho, SHA256 e cabeçalhos desses arquivos no fingerprint e nos eventos.

- Para a família bíblica: exige título bíblico anterior e pelo menos três linhas
  locais, das quais pelo menos 80% têm pontilhado separador.
- Para nomes sem título próprio: exige títulos de nomes nos dois vizinhos e
  estrutura local compatível em pelo menos 80% das linhas.
- Um título explícito de exclusão ou de outra família tem precedência.

Essa identificação recebe `ownership_inferred_from_neighbor_titles`; não é
um limite de seção certificado. O texto dos vizinhos não é incorporado às entradas.
Mudança de hash de um vizinho invalida o cache da tarefa dependente.

## Preservação das referências

Cada entrada mantém `entry_raw`, `text_raw`, `references_raw`, spans exatos,
hashes e `locator_parts`. O texto completo continua disponível mesmo quando
a interpretação não é possível.

- `29₈`: mantém `page_raw="29"` e `subscript_raw="₈"`, nunca página 298.
- `65₇₋`: conserva o intervalo aberto, sem inventar término.
- `67_6`: conserva a codificação OCR com underscore, sem reescrever o original.
- `69_13-70_1`: conserva o intervalo composto como uma ocorrência sem o
  reduzir a dois números independentes.
- `94₁₁ 94₁₁`: conserva duas ocorrências e dois spans.
- `9 n. 1.`: separa o número base e a nota; uma nota solta não herda página
  automaticamente.
- `ἀνάθεμα cf. 45₁₃`: `cf.` qualifica o locator material. Não engloba o próximo
  verbete e não vira automaticamente remissão para outro lema.
- `28, 2; 34, 1`: mantém grupos numéricos inteiros, com significado não
  confirmado. Não converte todas as componentes em páginas nem fixa a primeira
  como página e as restantes como linhas sem regra verificada.
- `GEN., I, 1 … 32, 4`: o locus `GEN., I, 1` fica separado do locator `32, 4`.
  Capítulo/versículo não são usados como destinos editoriais.

Subscritos continuam com `subscript_semantics_unverified`. A nota impressa de
PO022/313 comprova a paginação entre colchetes para aquelas tabelas, mas não
explica explicitamente subscrito = linha. A nota fica em `editorial_rules`, com
span e escopo de seção candidato; não é aplicada automaticamente a outro volume
ou página. Notas de PO015 também são preservadas sem normalização bíblica automática.

Em PO014, referências intercaladas com `Synod of (431)` ou outras descrições
permanecem parcialmente não interpretadas: um ano não é extraído como página.
Remissões internas como `cf. Πτολεμαῖος 11ᵃ` ficam literais no grupo, sem criar
destino para `11`. Trechos não compreendidos recebem flags/resíduos.

## Execução e resultados

Rodada concluída nos sete volumes PO cadastrados: **206 arquivos**, com o mesmo
OCR da execução genérica usada como baseline. Resultados em
`data/index_entry_parser/po_specialized_002/`; run ID
`4bc51721eb804889b65eb2d4cd4c55ab`. Banco separado:
`data/index_entry_parser/experiments.sqlite`, WAL e escritor único.

| Volume | Arquivos | Arquivos com unidades | Unidades candidatas |
| --- | ---: | ---: | ---: |
| PO010 | 66 | 5 | 435 |
| PO014 | 16 | 4 | 227 |
| PO015 | 7 | 7 | 469 |
| PO016 | 3 | 3 | 258 |
| PO017 | 3 | 0 | 0 |
| PO021 | 1 | 0 | 0 |
| PO022 | 110 | 6 | 298 |
| Total | 206 | 25 | 1.687 |

Os **181 arquivos sem candidatos** incluem regiões excluídas, calendários e
ownership não estabelecido. Não representam extração completa. Os 1.687
candidatos também não são gold. Existem 189 unidades com avisos que colocam
o diff em revisão; outras flags conservadoras continuam nas demais unidades.

Ganhos concretos verificados em regressões sobre OCR:

| Página | Genérico | PO especializado | Verificação |
| --- | ---: | ---: | --- |
| PO022/313 | 1 agrupamento incorreto | 51 candidatos | Separação de nomes, listas multilinha, subscritos e notas |
| PO022/318 | 3 agrupamentos incorretos | 20 unidades | Nomes distintos e `cf.` numérico; contagem conferida no OCR |
| PO015/297 | Referências frequentemente truncadas | 57 candidatos | `Ἀαρών` preserva as seis séries desde `28, 2` até `83, 12` |
| PO016/771 | Versículos confundidos com destinos | 83 candidatos | Primeiro locus bíblico aponta literalmente para `10` |

O comparativo completo está em `comparison.json`/`comparison.md`. Foram
conferidos mecanicamente **1.687 spans de unidades e 2.496 spans de componentes**
contra o OCR. Isso mede rastreabilidade textual, não correção do OCR ou precisão
editorial. Os resíduos agora são frequentemente registrados por linha; sua
quantidade não é comparável diretamente ao antigo contador por bloco/parágrafo.

Não foi possível nova conferência visual: os PNGs com o basename esperado das
amostras PO022/318, PO015/297 e PO016/771 não estavam presentes localmente.
Não foram inventados caminhos alternativos. Nenhuma API foi utilizada e
nenhuma alteração no banco real foi realizada.

### Comandos

Para reexecutar PO em um diretório novo, com reaproveitamento compatível:

```bash
python scripts/survey_index_entry_parser.py \
  --volume PO010 --volume PO014 --volume PO015 --volume PO016 \
  --volume PO017 --volume PO021 --volume PO022 \
  --workers 4 --resume \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --seed 42 --sample-per-stratum 3 --verbose \
  --out data/index_entry_parser/po_specialized_003
```

`--all-volumes` também seleciona o perfil PO automaticamente. Os outros volumes
mantêm os perfis anteriores. A alteração de código invalida conservadoramente
fingerprints antigos; a execução `_002` já foi produzida com a especialização.

Para outro sorteio sem parsing:

```bash
python scripts/survey_index_entry_parser.py \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --sample-run 4bc51721eb804889b65eb2d4cd4c55ab \
  --seed 73 --sample-per-stratum 3 \
  --out data/index_entry_parser/po_review_seed73
```

A rodada contém 66 itens sorteados em `sample.json`/`sample.md`, incluindo
resíduos e páginas sem candidatos. Não confundir concordância com o DB antigo
com validação. Nenhuma saída é importável automaticamente.

## Testes e limites restantes

**97 testes passaram** na suíte conjunta dos parsers, catálogo de formatos e
execução paralela. `tests/test_entry_parser_po.py` acrescenta 37 regressões:
subscritos, notas, duplicações, intervalos abertos/compostos, `cf.`, travessões,
fronteiras, fontes reais, separação bíblica, vizinhos e preservação de spans.

```bash
python -m pytest tests/test_entry_parser_po.py \
  tests/test_index_entry_parser_experiment.py tests/test_entry_parser_bulk.py \
  tests/test_entry_parser_formats_editorial.py \
  tests/test_entry_parser_formats_greek.py tests/test_entry_parser_formats_misc.py -q
```

Limites mantidos explicitamente:

- Calendários de PO010: datas, menológios romanos e múltiplos acontecimentos
  precisam de gramática própria. Menológio não é tomo.
- PO010/168 não tem locators numéricos transcritos; o parser não os inventa.
- PO022/316 tem OCR degradado e texto aparente de índice em `rodape`; a leitura
  e o ownership desse trecho permanecem pendentes.
- Grupos com vírgulas, superíndices e separadores possivelmente perdidos não
  recebem interpretação automática de página/linha.
- Herança bíblica e hierarquia entre blocos/páginas não são expandidas.
- Não há medição de precisão/recall global ou descoberta de índices ausentes
  do cadastro. A próxima avaliação deve usar amostras independentes e fac-símiles.

Catálogos que fundamentaram a extensão:
[formatos adicionais](index_parser_po_additional_formats.md),
[limites e convenções](index_parser_po_bounds.md) e
[baseline PO022](index_parser_formats_misc.md).
