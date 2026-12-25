# Folhas de rosto e referências entre volumes — experimento 2026-11-05

## Problema e decisão

Um índice num volume da coleção pode abranger vários tomos da obra de um autor.
PL010 contém um índice das obras de Hilário que remete tanto a PL009 quanto a
PL010. O romano `I` identifica o primeiro tomo de Hilário, não PL001. O arábico
`205` identifica a página da edição de Verona, não o arquivo físico 205.

A ligação depende de evidências independentes:

1. PL010/462: a nota do índice define romanos como tomos de Hilário e arábicos
   como páginas de Verona, reproduzidas em caracteres grandes no corpo.
2. PL009/7: `SANCTI HILARII PICTAVIENSIS EPISCOPI`, `OPERA OMNIA`, `TOMUS I.`.
3. PL010/7: mesmo autor/obra, `TOMUS II ET ULTIMUS.`.

As páginas 5 são títulos da coleção. Não se usa seu número de tomo como tomo da
obra. Os anos 1844/1845 e o impressor da folha de rosto são dados do exemplar
transcrito, **não datas automaticamente atribuíveis à edição de Verona**.

## Extração estruturada inicial

CLI `scripts/extract_title_pages_experiment.py`; implementação
`tools/indexing/title_page_experiment.py`; versão `title-page-literal-v1`.
Reutiliza o parser de blocos do scanner, os spans/hashes do parser experimental,
o inventário de arquivos físicos e a proteção de identidade do banco experimental.

A gramática inicial é deliberadamente restrita às folhas latinas `OPERA OMNIA`:
requer título, tomo, indicação de impressão e ano, únicos e na ordem esperada.
Guarda autor, título, tomo, declaração de edição, imprenta e ano. Cada campo cita
blocos cujos literais, posições no XML e hashes são preservados. A normalização
para comparação não substitui o texto original. Não usa bbox nem recorta imagens.

Formato resumido:

```json
{
  "version": "title-page-literal-v1",
  "collection_volume": "PL009",
  "physical": 7,
  "status": "structured_candidate",
  "work_tome_roman": "I",
  "collection_tome_roman": null,
  "fields": {
    "author_heading": {"text": "SANCTI HILARII PICTAVIENSIS EPISCOPI", "block_ids": ["b0", "b1", "b2"]},
    "work_title": {"text": "OPERA OMNIA", "block_ids": ["b3"]},
    "work_tome": {"text": "TOMUS I.", "block_ids": ["b9"]}
  },
  "verified": false
}
```

O registro completo inclui caminho real, hash do OCR, ID calculado em Python,
todos os blocos, demais campos e pendências. Identidades de coleção/obra, títulos
não reconhecidos e tomos conflitantes não são adivinhados. `unrecognized` quer
dizer que o formato não foi reconhecido; não prova que a página não seja título.

Agrupamento usa autor **e** título, com normalização limitada de caixa/pontuação.
`OPERA OMNIA` sozinho não reúne autores diferentes. O resultado é uma proposta
com listas de destinos por tomo; tomos duplicados continuam ambíguos. Não há
união automática de obras, nem importação de xrefs na produção.

## Ligação com o localizador experimental

`parser-target-window-v3` agora exige obra, edição e evidências para rotas entre
volumes ou com tomos explícitos. Os dois perfis PL010 foram enriquecidos com as
fontes das folhas de rosto. O localizador valida:

- fonte/trechos/hashes da nota editorial e da identificação do destino;
- a evidência de destino pertence ao volume declarado;
- a folha estruturada sustenta o tomo declarado;
- mesmo nome de obra não combina folhas de autores/títulos divergentes;
- o tomo da referência concorda com sua rota; séries desconhecidas não usam o
  volume de origem como fallback.

Essas validações conferem consistência e proveniência da interpretação declarada;
não fazem compreensão semântica universal das notas editoriais. Os perfis ainda
precisam ser estabelecidos com revisão editorial.

Cada referência registra `index_volume`, `target_volume`, `cited_work`,
`cited_edition`, `cited_tome`, `cross_volume`, `binding_id` e `route_status`.
`volume_bindings.json` guarda as evidências e as folhas estruturadas. As mesmas
ligações ficam no `config_json` da execução no SQLite experimental; seus IDs são
referidos pelos resultados. Uma rota pode estar estabelecida e a página continuar
sem localização, como `I, 205`, cujo marcador está ausente do corpo OCR.

A edição citada vem do perfil e da nota do índice, não é extraída artificialmente
da folha de rosto. No futuro, outro consumidor pode usar esses dados; neste piloto
não foram alterados os resolvedores de produção nem a pipeline Codex/Jev.

## Execuções e resultados

```bash
python scripts/extract_title_pages_experiment.py \
  --volume PL009 --volume PL010 --front-pages 12 \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --out data/index_entry_parser/title_pages_next
```

`--page 7` permite selecionar uma página explícita em cada volume, inclusive
fora das primeiras páginas. `--page` e `--volume` são repetíveis. O padrão examina
12 posições físicas por volume, sem varredura integral. Fontes ausentes ou com
mais de um candidato são registradas em `issues`, nunca escolhidas arbitrariamente.

Execução realizada: `data/index_entry_parser/title_pages_pl009_pl010_002/`:
24 páginas, duas folhas estruturadas, duas páginas de título da coleção para
revisão, 20 formatos não reconhecidos, uma proposta de ligação I→PL009 / II→PL010.
Run `3f164a1ca2194a56b97496898c1343fe`. Artefatos: `records.json`,
`xref_proposals.json`, `config.json`, `summary.json`. No SQLite WAL: tabelas
`title_page_runs` e `title_page_records`. Um banco alheio ao experimento é recusado.

O reprocessamento PL010 está em
`data/index_entry_parser/targets_pl010_bibliographic_002/`. Das 172 referências
estritamente elegíveis, **72 devem ser procuradas em PL009 e 100 em PL010**.
Continuam 103 janelas candidatas, 36 faltas de fronteira, 32 ambiguidades e uma
ordem invertida; a nova camada explica/valida o volume, não inventa páginas.

## Validação e limites

134 testes passaram na suíte de parser/auditoria/localização/folhas de rosto.
Regressões cobrem proveniência literal, separação coleção/obra, ano do exemplar,
tomos ambíguos, autores diferentes, evidência ausente/alterada, volume/tomo
conflitante, série sem fallback, banco experimental WAL e recusa de banco alheio.
Nenhuma chamada de inferência, nenhuma alteração de OCR ou banco de produção.

Este é um primeiro perfil funcional, não um extrator universal de folhas de
rosto. Títulos gregos, franceses, PO, catálogos, múltiplas obras por volume e
folhas compostas precisam de perfis ou extração multimodal específica. Os
literais já coletados permitem estender o estudo sem tratar desconhecido como
resolvido. Correspondência exata de autor/título pode perder equivalências
ortográficas, mas não deve ser relaxada sem revisão das propostas.

## Levantamento de todos os volumes — 2026-11-05

Executado o recorte das posições físicas 1–12 de **407 diretórios de volume/parte**
presentes no corpus, com 20 workers de leitura e escrita coordenada no SQLite
experimental. Inclui nomes subdivididos como `PG086.01` e `PL115-1`; não colapsa
as partes nem supõe que a numeração da obra seja seu sufixo. Isso é um levantamento
das páginas iniciais de todos os diretórios, não uma leitura integral dos livros.

```bash
python scripts/extract_title_pages_experiment.py \
  --all-volumes --front-pages 12 --workers 20 \
  --experiment-db data/index_entry_parser/experiments.sqlite \
  --out data/index_entry_parser/title_pages_all_next
```

Execução final: `data/index_entry_parser/title_pages_all_front12_003/`,
run `d6a98fab458e4fdc8991f5eef7257931`. As execuções 001/002 permanecem como
histórico: examinavam os 395 nomes sem sufixos; a conferência do inventário revelou
as 12 partes adicionais, incorporadas à versão final do seletor.

| Coleção | Diretórios de volume/parte | Páginas lidas | Estruturadas | Sinal de coleção/revisão | Não reconhecidas |
|---|---:|---:|---:|---:|---:|
| PG | 164 | 1.968 | 0 | 282 | 1.686 |
| PL | 223 | 2.676 | 2 | 329 | 2.345 |
| PO | 20 | 240 | 0 | 38 | 202 |
| Total | 407 | 4.884 | 2 | 649 | 4.233 |

**Nenhum erro de leitura, arquivo ausente ou duplicidade física no recorte.**
Conferidos 4.884 registros persistidos na execução do SQLite. `collection_title_requires_review`
é uma proteção lexical pela presença de PATROLOGI..., não uma classificação
certificada de folha de coleção. `unrecognized` inclui páginas sem conteúdo útil,
prefácios/catálogos e folhas de rosto em formatos não suportados; não equivale a
ausência de metadados. As duas extrações continuam sendo PL009/7 e PL010/7, com
uma proposta de xref entre os tomos de Hilário. O perfil inicial é muito específico;
não há evidência de cobertura geral satisfatória.

`format_diagnostics.json` registra **349 páginas com sinais literais de título/tomo**.
As contagens abaixo se sobrepõem, não são classes exclusivas nem medidas de recall:

- 201 páginas com bloco isolado `OPERA OMNIA`.
- 290 com uma forma de tomo fora da gramática romana inicial, incluindo nomes
  por extenso, qualificadores ou pontuação diferente.
- 191 com ano isolado sem ponto final.
- 326 sem ano isolado com ponto, como exigia o perfil inicial.
- 57 sem tomo isolado; 25 sem indicação de impressão única reconhecida.
- 21 também acionam a proteção lexical de título da coleção.

Conferência dirigida de formatos no OCR, preservada em `sample_review.json`:

| Fonte | Formato encontrado | Tratamento ainda necessário |
|---|---|---|
| PL013/7 | Vários autores, `OPERA OMNIA`, sem tomo isolado | Autorias múltiplas e obras adicionais, sem juntar tudo sob um autor |
| PL102/5 | `TOMUS UNICUS.`, ano `1851`, seção `ACCEDUNT` | Tomo único e ano sem ponto; distinguir obra principal/adicionais |
| PG149/7 | Título específico bilíngue, `TOMUS POSTERIOR.`, `1865` | Preservar qualificador sem presumir ordinal II; título além de OPERA OMNIA |
| PO023/7 | Coleção `PATROLOGIA ORIENTALIS`, `TOMUS VICESIMUS TERTIUS` | Ordinal da coleção, separado das obras/fascículos; procurar folhas internas em etapa posterior |

Esses exemplos foram escolhidos por formato, não constituem teste aleatório de
precisão. Não houve nova leitura visual ou inferência. Próximo passo: adicionar
gramáticas separadas e regressões para esses formatos antes de aumentar o
recorte ou promover propostas de ligação. Não converter `POSTERIOR` automaticamente
em `II`, nem o ordinal da coleção em tomo da obra.

Artefatos novos: `volumes.csv` e `report.md` com uma linha por diretório, além de
`format_diagnostics.json`. As informações originais continuam em `records.json`,
com hashes e spans, permitindo novas análises sem inferência. Validação da mudança:
**34 testes focados passaram**, incluindo descoberta das partes, leitura paralela,
erro de codificação, fontes ambíguas e diagnóstico sem promoção de status.
Nenhuma alteração no OCR/banco de produção, nenhuma chamada de API.
