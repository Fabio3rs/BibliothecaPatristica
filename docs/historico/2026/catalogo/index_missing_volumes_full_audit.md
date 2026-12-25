# Índices ainda fora do catálogo — leitura integral dos volumes ausentes

Auditoria de 2026-11-07. Saída final:
`data/index_catalog/missing_volumes_full_20261107_002/`.

## Resultado

O catálogo experimental representa 266 dos 407 volumes/partes; 141 continuam
fora dele: 59 PG, 74 PL e 8 PO. Foram examinados todos os **98.929 arquivos OCR
disponíveis desses 141 volumes**, com 20 processos, sem erros de leitura,
ambiguidade de arquivo ou escrita no catálogo/fontes. Esta rodada investigou
presença e notação; não extraiu novos verbetes nem localizou destinos.

A revisão dos 12 volumes com títulos candidatos separou:

| Situação | Volumes |
| --- | ---: |
| Índices de nomes, assuntos, palavras ou Bíblia presentes, ainda sem registros no catálogo | 7 |
| Catálogos, resumos de livros ou listas de capítulos/fórmulas entre os títulos candidatos | 5 |
| Outros materiais editoriais detectados, sem título de índice selecionado nesta leitura | 121 |
| Sem título de índice reconhecido e sem regiões no inventário histórico | 8 |
| Total | 141 |

Os 121 e os oito últimos não estão certificados como volumes sem índices.
O detector pode não reconhecer um título; o OCR pode omitir material impresso.
A presença dos outros 266 volumes no catálogo também não prova que todos os
índices desses volumes estejam completos.

## Sete volumes com índices recuperáveis

Páginas abaixo são físicas. Intervalos são pistas de inspeção, não fronteiras
certificadas de seções. Há continuações sem cabeçalho reconhecido.

| Volume | Páginas/pistas examinadas | Conteúdo e notação |
| --- | --- | --- |
| PG114 | 79–84 | Índices da Diatriba: autores gregos, santos/assuntos; primeira abertura explica remissão a números entre colchetes no texto. Páginas 79 e 84 são mistas. |
| PO002 | 568–570 | Nomes próprios gregos/siríacos; páginas e linhas, variantes e remissões a Assémani/Bedjan/Synaxarium. |
| PO007 | 98–100 | Nomes próprios e citações bíblicas. A tabela bíblica em 100 conserva referências; a onomástica em 98 tem omissões numéricas no OCR. |
| PO008 | 195, 199, 203, 205–215; 706–717 | Tabelas siríacas e gregas, Bíblia, manuscritos, assuntos; outro fascículo possui livro/cânon/página. Nem todos esses títulos eram reconhecidos. |
| PO011 | 294–300; 396–397; 496–510 | Índices grego/francês, nomes, Bíblia e palavras siríacas. A tabela iniciada em 501 inclui também referências a outro fascículo do tomo X. |
| PO013 | 106–115; 333–338 | Nomes franceses/etíopes, palavras, Bíblia e nomes siríacos. Há declarações explícitas de página/linha e paginação entre colchetes. |
| PO018 | 519 | Citações bíblicas remetendo a divisões nomeadas: Amulette K, Textes divers 11, Liturgie 9 etc.; não a simples números de página. |

Foram conferidos visualmente os fac-símiles PG114/79, PO007/98 e PO008/706.
A presença nos outros casos foi conferida no OCR; isso não constitui validação
visual integral ou revisão humana de qualidade.

Evidências portáteis, citações literais, spans, caminhos, revisão e próxima
gramática: `docs/fixtures/index_rebuild/missing_volumes_full_review.json`.
Esse arquivo guarda 12 casos, incluindo os cinco controles abaixo. Os hashes
registram a versão lida; não são uma condição para considerar o índice existente.

## Por que ficaram de fora

Em uma abertura examinada de cada um dos sete volumes, o cache regional anterior
já tinha o mesmo texto (hash idêntico) e classificava o título como `running_header`,
com motivo `top_or_numbered_heading_is_not_a_section_boundary`. Não houve abertura
regional suficiente para encaminhar o material à extração.

Muitos desses índices ficam no meio do volume, ao terminar um fascículo. A
sondagem anterior, limitada aos primeiros oito/últimos 24 arquivos e extremos de
regiões conhecidas, não os selecionou. Ler somente regiões já descobertas repetia
a omissão inicial.

O script de auditoria agora oferece `--all-pages`: lê todos os arquivos dos
volumes ausentes e preserva títulos mesmo quando classificados como cabeçalho.
Não transforma automaticamente um cabeçalho repetido em nova região.

O reconhecedor comum ganhou variantes delimitadas de título:
`TABLE GRECQUE/FRANÇAISE/ÉTHIOPIENNE DES NOMS PROPRES`, `INDEX DES NOMS PROPRES`,
`TABLE DES RENVOIS À L’ÉCRITURE`, `TABLE DES PASSAGES DE LA BIBLE`,
`INDEX DES PASSAGES DE LA SAINTE ÉCRITURE` e `TABLE ALPHABÉTIQUE DES MATIÈRES`.
`TABLE ANALYTIQUE DES MATIÈRES` permanece sumário. Menções em prosa não são títulos.

A repetição integral passou de 56 para 63 ocorrências de títulos elegíveis,
acrescentando sete páginas em PO008/PO013, sem alterar os 12 volumes candidatos.
Ocorrências de títulos não são contagens de índices ou verbetes: incluem cabeçalhos
repetidos, e um índice pode continuar em páginas sem título detectável.

## Controles e restante da fila

- PG060/15: catálogo das obras no tomo, já conhecido.
- PG139/552: `INDEX LIBRORUM XIV`, resumos bilíngues dos livros do Thesaurus.
- PG160/652: capítulos gregos agrupados por livro.
- PL129/696 e 698: listas ordinais de fórmulas; remissão explícita a PL087.
- PO017/549–550: sumário de obras/fascículos com referências a tomos distintos.

São materiais estruturáveis, mas não devem inflar a contagem de índices
onomásticos recuperados. Os oito sem sinais reconhecidos são PG007.01, PG047,
PG071, PG087.01, PL034, PL036, PL044 e PL180. A lista completa dos 141, com causas
por camada, está em `volumes.csv`/`volumes.json` da execução final.

## Próxima execução de extração

Atualização de 2026-11-07: os sete volumes confirmados abaixo receberam gramáticas
e foram incorporados ao catálogo experimental com **5.685 registros novos**.
O catálogo passou a 273 volumes representados. Resultados, limites e comando de
reconstrução estão em [reviewed_missing_index_recovery.md](../recuperacao/reviewed_missing_index_recovery.md).
As estatísticas anteriores deste documento permanecem como baseline da descoberta.

1. PO011/496 e PO013/333–334: reutilizar a gramática de citações bíblicas de
   PO009, preservando o fascículo/paginação de cada tabela.
2. Tabelas de nomes e palavras de PO002/PO008/PO011/PO013: preservar páginas,
   subscritos, notas e variantes; delimitar cada região antes de extrair.
3. PG114: reconhecer as aberturas descritivas abaixo do cabeçalho e as páginas
   mistas; aplicar cláusulas/herança e o mapa interno declarado pelo índice.
4. PO008/706 e PO018/519: usar gramáticas de divisões editoriais explícitas.
   Em PO008 o fac-símile distingue cânon em negrito de página; quando o OCR perde
   essa diferença, conservar alternativas em vez de tratar todo número como página.
5. Em PO007, extrair primeiro o índice bíblico disponível. Marcar separadamente
   as omissões do onomástico para recuperação posterior de versões OCR.

Nenhuma dessas etapas necessita começar por embeddings: primeiro recuperar o
material que não chegou a ser selecionado e interpretar as convenções declaradas.

## Reprodução

```bash
python scripts/audit_index_missing_volumes.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004/by_volume.csv \
  --regions data/index_entry_parser/editorial_regions_all_v2_002/sections.jsonl \
  --campaign data/index_catalog/unrepresented_regions_20261106_002 \
  --region-cache data/index_entry_parser/editorial_region_cache \
  --workers 20 --all-pages \
  --out data/index_catalog/missing_volumes_full_rebuild
```

O diretório de saída deve ser novo. O cache é opcional e apenas explica a
detecção anterior; todos os OCRs selecionados são relidos. A população depende
do catálogo de entrada: após novas incorporações, menos volumes estarão ausentes.

Validação: 81 testes de auditoria, regiões e proveniência passaram. Foram duas
leituras integrais dos 141 volumes, antes/depois das variantes de título; a saída
final registra parâmetros e fingerprints do código. Nenhuma inferência paga.
