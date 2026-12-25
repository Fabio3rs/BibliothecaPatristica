# Gramáticas literais de PO008 e PO018

Implementação: `tools/indexing/po_named_index_grammar.py`. Seleção reproduzível:
`docs/fixtures/index_rebuild/po_named_index_sections.json`.

A seleção contém nove seções, 35 arquivos físicos e dois volumes. Os limites são
recomputados pelos títulos literais no OCR atual; o caminho/hash de uma versão
antiga não é requisito de leitura. Nenhuma inferência nem escrita nas fontes ou
nos bancos canônicos é necessária.

## Seções e convenções

| Volume / físicos | Título ou material | Tratamento |
|---|---|---|
| PO008 195–198 | TABLE DES NOMS PROPRES SYRIAQUES | Nome + cauda numérica literal; ambiguidade página/linha preservada |
| PO008 199–202 | TABLE DES MOTS SYRIAQUES ÉTRANGERS OU REMARQUABLES | Mesma gramática, sem unir palavras minúsculas como continuação automaticamente |
| PO008 203–204 | TABLE GRECQUE DES NOMS PROPRES ET DES MOTS REMARQUABLES | Linhas gregas independentes, inclusive lemas minúsculos |
| PO008 205 | TABLE DES RENVOIS A L'ÉCRITURE | Gramática bíblica compartilhada |
| PO008 206 | TABLE DES MANUSCRITS UTILISÉS | Cota do manuscrito é proprietário, cauda após pontilhado é referência |
| PO008 207–215 | TABLE ALPHABÉTIQUE DES MATIÈRES | Gramática compartilhada; candidatos, com risco de segmentação de prosa |
| PO008 706–715 | TABLE ALPHABÉTIQUE, Canons des Apôtres | Livro / cânon / página do fascículo |
| PO008 716–718 | TABLE DES PASSAGES DE LA BIBLE | Gramática bíblica; termina antes de TABLE DES CHAPITRES na mesma página718 |
| PO018 519 | INDEX DES PASSAGES DE LA SAINTE ÉCRITURE | Divisão nominal + código do documento, sem interpretação como página |

### Evidências das folhas de abertura

PO008/706, fonte `teste/PO008/text/b44b3c65-b6a1-4d11-84f8-04b95b885221-706.txt`:

> Les chiffres romains indiquent le livre; les chiffres gras, le numéro du canon; les autres chiffres, la pagination du fascicule.

Conferência visual em `teste/PO008/images/PO008-706.png` confirmou essa distinção.
`Aaron. I. 48, 77; 51, 81; 52, 88; 71, 113.` produz livro I, cânones
48/51/52/71 e páginas candidatas77/81/88/113. Cânones não entram na lista de
páginas. O texto OCR perdeu o negrito: a posição sintática é uma interpretação
candidata, registrada como `boldface_not_preserved_in_ocr`. `Intr. 4, 7` produz
páginas da introdução, sem cânon. Livro herdado não atravessa verbetes.

PO008/207, fonte `teste/PO008/text/7cae01a2-872f-4eb3-ae61-d1d4a837e1a9-207.txt`, nota1:

> Nous ajoutons cette table à l'usage des lecteurs qui ne lisent pas le syriaque. Elle ne fait pas d'ailleurs double emploi avec les tables précédentes des noms propres, car elle est consacrée plus spécialement aux matières.

A nota distingue a tabela temática das listas de nomes anteriores. Não é
fundamento para converter todos os números da prosa em páginas: datas, capítulos
e notas podem coexistir nos candidatos desta família. Não há certificação de
atribuição para essa seção nesta execução.

PO018/519, fonte `teste/PO018/text/cd2a5d23-7480-4116-a783-fb49cc50a195-519.txt` e
fac-símile `teste/PO018/images/PO018-519.png`: a própria tabela declara divisões
`Amulette(s)`, `Textes divers`, `Liturgie` e `Livres canoniques`. A leitura visual
confirmou que `Textes divers 11` e `Liturgie 9` são códigos dentro dessas divisões.
O parser registra `named_document`, `division_raw`, `division_span` e `codes`,
sem fabricar um destino físico. O contexto bíblico é herdado apenas quando o
proprietário contém travessão, com evidência literal do último nome de livro.

PO008/195, fonte `teste/PO008/text/46a31c44-0a2a-4f46-8ae0-a6ffdc48352a-195.txt` e
fac-símile `teste/PO008/images/PO008-195.png`: os números pequenos são subscritos
no impresso, mas o OCR frequentemente os transforma em vírgulas, omite números
ou duplica texto entre colunas. `page_line_or_page_list` conserva essa incerteza.
Não corrigimos números usando a imagem nem reconstruímos linhas ausentes.

## Algoritmo e limites

- Cada registro conserva `owner_raw`, `reference_raw` e os intervalos literais no
  XML original; o validador comum verifica igualdade dos trechos.
- Cânones são reconhecidos por início de verbete + qualificador `I.`, `II.` ou
  `Intr.`; linhas seguintes são mantidas dentro do mesmo bloco. Grupos numéricos
  após pontuação herdam o livro dentro da entrada. Texto entre grupos permanece
  explícito, sem criar sublemas ou relações de propriedade inexistentes.
- O negrito não é recuperável pela gramática textual. Pontos que substituem
  vírgulas são tolerados como candidatos, sem alterar a referência original.
- Cotas numéricas de manuscritos ficam à esquerda do pontilhado. O travessão de
  repetição preserva a evidência do proprietário anterior; bibliotecas e séries
  de cotas ainda requerem contexto adicional para navegação especializada.
- Em índices siríacos/gregos, linhas sem cauda numérica segura ficam residuais;
  isso impede agregar dezenas de palavras minúsculas numa entrada única.
- Em PO008/718 há continuação bíblica dentro de um bloco marcado `cabecalho`, com
  duas colunas intercaladas. Essas linhas são preservadas como resíduo; não se
  infere propriedade a partir de espaços ou bbox aproximado.
- Conferência das três imagens foi feita pelo agente, não é amostra humana
  independente nem demonstração de recall de todas as seções.

## Reprodução e resultado inicial

```bash
.venv/bin/python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/po_named_index_sections.json \
  --workers 2 --out data/index_catalog/po_named_sections_rebuild
.venv/bin/python -m pytest -q tests/test_po_named_index_grammar.py
```

Execução isolada inicial: **1.731 candidatos** (1.700PO008, 31PO018), todos com
referência literal; 35arquivos, nove seções, zero propostas com spans inválidos.
Destes, 556 possuem namespace `book_canon_page`, 400 `page_line_or_page_list`,
31 `named_document`. Restantes incluem páginas e remissões textuais. Esses
números são de extração, não de destinos já localizados ou verbetes certificados.
Os resultados podem crescer quando a gramática bíblica compartilhada melhorar.

Nove testes cobrem: separação cânon/página, herança local, listas multilinha,
introdução, números órfãos, divisões nominais, travessão bíblico, minúsculas
gregas, cotas de manuscritos e fronteiras de seção. O runner da campanha gera
banco experimental, resíduos e inventário; a integração ao catálogo é decisão
separada do executor principal.

## Revisão pontual dos manuscritos de PO008/206

A revisão do OCR e do fac-símile `teste/PO008/images/PO008-206.png` distingue
problema de fonte e problema de segmentação. O arquivo atual contém literalmente
`add. 14650 (A . . . . . . Pages. 5, 11 à 156`, sem parêntese de fechamento; o
parser não o cortou. Quando o OCR fornece `(A)`, o fechamento é preservado. Quando
falta, registra-se `unbalanced_parenthesis_in_source_owner`, sem completar texto.

As cotas126,127,232,257 seguem `Coislin 118` no impresso. A gramática passa a
registrar a herança como candidata, com span da palavra `Coislin`, mantendo o
proprietário literal `257` e oferecendo o rótulo pesquisável `Coislin 257`.
Títulos de coleção são mantidos como evidências candidatas porque os cabeçalhos
das duas colunas aparecem intercalados no XML. Subtítulos explícitos `1º de
Londres`, `2º de Paris` e `3º de Berlin` guardam evidência local; um novo subtítulo
ou cabeçalho `Pages.` encerra a herança da série anterior. Não se usa bbox.

Após essa revisão, **11 testes passam**. A seleção bíblica PO008/716–718 solicita
explicitamente a família compartilhada `scripture_single_period`, pois717 usa
um ponto simples entre passagem bíblica e página de destino.
