# Títulos, livros e catálogo manuscrito: PG130 / PG150

Campanha mecânica de 2026-11-06. Fontes e bancos canônicos somente leitura.
Resultados adicionados ao catálogo experimental indicado por `data/index_catalog/current_search.json`.

## Ganho desta campanha

| Seção | Ocorrências estruturadas | Com destino candidato | Sem destino local |
|---|---:|---:|---:|
| PG130, títulos da Panoplia | 58 | 56 | 2 |
| PG150, sete livros de Cabasilas | 14 | 14 | 0 |
| PG150, catálogo de homilias de Caleca | 60 | 1 | 59 |
| Total | 132 | 71 | 61 |

São 127 registros com referência literal, 75 ligações item/arquivo e zero propostas
com spans inválidos. Os 56 títulos representam 28 divisões em duas línguas; os
14 livros representam sete divisões em duas línguas. Essas contagens não são
132 obras distintas nem uma medição de precisão. Os apêndices bilíngues permanecem
pesquisáveis sem ordinal. Nos destinos numerados localizamos a abertura da divisão,
não todas as suas páginas de continuação.

O catálogo de homilias tem 60 itens, 57 com `Fol.` explícito; itens 1, 10 e 11 não
recebem fólios inventados. `verso` é preservado quando expresso. Ausência de `verso`
não é convertida automaticamente em `recto`. Título, incipit, sequência, fólio e
seus spans ficam no JSON estruturado de cada registro, juntamente com o texto original.

## Convenções e fontes

- **PG130/22–23:** `ΠΙΝΑΞ / INDEX LIBRI PANOPLIA DOGMATICA INSCRIPTI`.
  `Titulus / Τίτλος` introduz os títulos I–XXVIII; `Appendix / Παράτιτλος` é
  independente e não pode ser concatenado ao título XXVIII. Em 23 a tabela acaba
  antes de `EUTHYMII MONACHI`; o texto começa na mesma página. Busca de aberturas
  limitada a 23–672 (até XXVIII), não uma afirmação do fim da obra.
- **PG150/251:** `INDEX LIBRORUM`, sete `Liber / Λόγος`. A tabela acaba antes de
  `ΝΙΚΟΛΑΟΥ ΤΟΥ ΚΑΒΑΣΙΛΑ`. As aberturas I–VII foram encontradas em
  251, 265, 289, 295, 317, 323 e 347. Não confundir com cabeçalhos correntes
  como `DE VITA IN CHRISTO LIB. I.`.
- **PG150/129–130:** `JOANNIS CALECÆ HOMILIARUM INDEX`. A explicação literal é
  `(Apud Montfaucon, Bibl. Coislin., p. 402, cod CCCLXXXVI, sæc. xiv.)`.
  Assim, `Fol. 146` é fólio do manuscrito Coislinianus 386, não página física de
  PG150. A explicação recebe caminho, span e hash verificados a cada execução.
  A sequência termina no item 60, antes de `Postea sequitur Lectionarium`.
  O item 53 possui incipit coincidente com a abertura do sermão impresso em
  **PG150/131**. Busca mecânica restrita a 131–133: prefixo de até 12 palavras,
  mínimo sete palavras/40 caracteres, caixa/acentos/pontuação normalizados,
  somente começo de bloco principal. Continua sendo candidato, pois incipits
  compartilhados são possíveis. As outras 59 não foram encontradas nessa janela;
  isso não prova ausência em todo o corpus.

Caminhos e hashes dos OCRs, limites literais e escopo da busca estão no plano
`docs/fixtures/named_division_sections.json` e nos artefatos `plan.json`,
`regions.jsonl` e `body_manifest.jsonl` da execução.

## Regras reutilizáveis e limites

`tools/indexing/named_division_formats.py` não seleciona regras pelo nome do volume.
O plano seleciona três famílias: `title_number`, `book_number` e `manuscript_homily`.
Mapas de destinos são separados por **section_id**, inclusive para duas obras do
mesmo volume. Um teste end-to-end cobre duas seções com título I em arquivos distintos.

A primeira execução tinha 67 registros com destino. A interpretação de quebras de
linha codificadas como `&amp;#10;` e marcadores `[b]` recuperou mais quatro ocorrências
bilíngues (títulos VII e XV), sem alterar seus textos ou offsets. A normalização
estrutural mantém o comprimento da fonte e conserva evidências literais. `ς` no
contexto numérico de títulos gregos é tratado como variante de stigma (6).

PG130/170 e /512 têm desacordo entre ordinais gregos e latinos no OCR (III/X e
XVI/XIX). Os candidatos alternativos permanecem com
`parallel_heading_ordinals_disagree` e `same_internal_key_in_multiple_files` quando
aplicável. Não se corrigiu a fonte nem se certificou a leitura. Essas divergências
explicam quatro ligações alternativas além das 71 ligações mínimas item/destino.

A extração não comprova completude do OCR. Cabeçalhos, introduções e material não
reconhecido permanecem nos resíduos da campanha. Não foram consultados modelos nem
bases de versões OCR nesta rodada; os obstáculos tratados eram de sintaxe no OCR atual.

## Conferência visual de desenvolvimento

Foram examinados seis fac-símiles completos, sem recortes baseados em bbox:

| Imagem | Verificação |
|---|---|
| `teste/PG130/images/PG130-023.png` | Títulos XIX–XXVIII, apêndice e início do corpo na mesma folha |
| `teste/PG130/images/PG130-110.png` | Abertura do título VII, antes encoberta por entidades de quebra de linha |
| `teste/PG130/images/PG130-472.png` | Abertura do título XV, antes encoberta por `[b]` |
| `teste/PG150/images/PG150-130.png` | Catálogo 6–60, notação Fol./verso, item 53 e encerramento |
| `teste/PG150/images/PG150-251.png` | Sete livros bilíngues e abertura do primeiro livro |
| `teste/PG150/images/PG150-131.png` | Incipit e título do sermão correspondente ao item 53 |

É inspeção do agente durante desenvolvimento, não amostra humana cega nem certificação
individual dos 132 registros. Nenhuma métrica de Recall/Precision foi inferida dessas imagens.

## Reexecução após correções do OCR

```bash
.venv/bin/python scripts/recover_internal_index_sections.py \
  --plan docs/fixtures/named_division_sections.json \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/named_divisions_replay_001 --workers 2
```

A saída deve ser nova. A execução relê o OCR e recalcula os spans das fronteiras,
inclusive quando o volume já está representado. Ela não modifica o catálogo.
Compare os resultados antes de importar uma revisão; o importador rejeita colisões
com interpretações já existentes em vez de substituí-las silenciosamente.

Execução selecionada: `data/index_catalog/named_divisions_20261106_003/`.
001 e 002 são diagnósticos, não foram importadas. Testes focados: **88 passaram**,
incluindo os 80 testes anteriores. Próximos volumes com pistas de índice e ainda sem
registros selecionados: PG160, PL129 e PL148.

## Catálogo consolidado após importação

- 378.020 registros em 263 de 407 volumes/partes.
- 294.061 registros com destinos candidatos; 83.959 sem destino.
- 792.778 pares item/arquivo, sem remover os pares anteriores.
- Ganho incremental: +132 registros, +71 registros localizados e +75 pares.
- 144 volumes ainda sem registros selecionados: três com pistas de índice,
  128 com outras pistas editoriais e 13 sem pistas detectadas.

A proporção global com candidatos caiu ligeiramente de 77,798% para 77,790%, pois
agora também conservamos 59 descrições de homilias com referências de manuscrito.
Isso amplia o catálogo pesquisável sem fabricar ligações locais.
