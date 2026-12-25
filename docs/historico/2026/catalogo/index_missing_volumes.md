# Volumes fora do catálogo experimental — 2026-11-07

O catálogo `data/index_catalog/consolidated_search_20261106_001/search.sqlite`
representa 264 dos 407 volumes/partes. Os 143 ausentes são 60 PG, 74 PL e 9 PO.
Ausência no catálogo não comprova ausência de índice no impresso.

## Inventário e execução anterior

| Situação no inventário regional histórico | Volumes |
| --- | ---: |
| Somente outros materiais editoriais, fora do filtro de índices | 128 |
| Sem sinais regionais registrados | 13 |
| Sinais de índice, mas sem registros no catálogo | 2 |

Os dois últimos com sinais são PG160 e PL129. O filtro `INDEX_KINDS` em
`tools/indexing/unrepresented_region_recovery.py` não seleciona `capitula`,
`work_catalog`, `contents_catalog` ou `work_summary`. Portanto, há material
estruturável excluído por escopo, não necessariamente por dificuldade do parser.

Na campanha `global_targets_20261106_004`, 79 desses volumes não tiveram páginas
selecionadas; 64 tiveram seleção. Ela produziu 27 unidades e zero grupos de
referências nesse conjunto: PG056 (18), PL047 (3), PL083 (6). Esses números
descrevem aquela campanha, não todas as tentativas posteriores.

## Nova sondagem reproduzível

Execução com 20 processos, leitura de 5.672 OCRs: primeiros oito e últimos 24
arquivos de cada volume, extremos das regiões históricas e um vizinho de cada
lado. Não foi uma nova leitura integral dos 143 volumes. Fontes e catálogo foram
abertos somente para leitura; nenhuma inferência ou importação foi realizada.

Saída: `data/index_catalog/missing_volumes_20261107_002/`.

- `volumes.csv` e `volumes.json`: lista completa dos 143 e motivos por camada.
- `pages.jsonl`: páginas examinadas, títulos, spans, hashes e eventos do cache.
- `index_heading_candidates.json`: pistas atuais para seleção de parser.
- `summary.json` e `report.md`: contagens e relatório completo.

Rotas automáticas: 125 com outros materiais históricos; 12 sem título de índice
na janela sondada; quatro com novas pistas de índice; dois formatos já conhecidos
sem extração. São categorias de triagem, não classificações definitivas do volume.
As quatro novas pistas incluem dois catálogos, conforme a leitura abaixo.

As duas seleções sem arquivo são PG001/743 e PL102/573, um passo além dos últimos
arquivos existentes (742 e 572). Resultam da expansão de vizinhança; não são
evidência de OCR perdido. Não houve erro de leitura nos arquivos existentes.

## Achados conferidos no OCR e no cache de sinais

| Volume/página física | Material | Motivo e tratamento |
| --- | --- | --- |
| PO009/678 | `TABLE DES CITATIONS` | Índice bíblico presente, abertura reconhecida apenas como cabeçalho corrente. |
| PO009/680–684 | Tabela alfabética de nomes próprios siríacos e palavras estrangeiras ou notáveis | Índice misto onomástico/lexical presente, mesma falha de abertura. |
| PG151/687–690 | Índice alfabético dos assuntos das homilias de Gregório Palamas | Título dividido entre blocos de cabeçalho; não criou região de índice. |
| PG060/15 | `INDEX OPERUM S. JOANNIS CHRYSOSTOMI, QUÆ IN NONO TOMO CONTINENTUR` | Catálogo de obras, com colunas e referências Savil./Morel.; não é índice onomástico. |
| PO017/549–550 | `INDEX`, conteúdos de obras e fascículos | Sumário com escopos Tome XV e Tome XVII; exige preservar o volume citado. |
| PG160/652 | `ΠΙΝΑΞ ΤΗΣ ΤΟΥ ΠΛΗΘΩΝΟΣ ΝΟΜΩΝ ΣΥΓΓΡΑΦΗΣ` | Capítulos gregos numerados por livro; a numeração não é paginação. Tentativa regional posterior sem entradas novas. |
| PL129/696 e 698 | `FORMULÆ ANTIQUÆ DE EPISCOPATU`; `INDEX FORMATARUM SEQUENTIUM` | Listas ordinais, escopo de seção e remissão a PL087; tentativa regional posterior sem entradas novas. |

Os intervalos acima indicam páginas examinadas, não certificação de limites
completos. Nesta rodada houve inspeção textual, não nova conferência visual.

Fontes exatas dos achados novos:

- `teste/PO009/text/0e03511b-9b6c-4829-bbf9-93e57563b56b-678.txt`
- `teste/PO009/text/0e03511b-9b6c-4829-bbf9-93e57563b56b-680.txt`
- `teste/PG151/text/68ac5c7d-63d1-4c33-b041-a86e3994a693-687.txt`
- `teste/PG060/text/bcaaad3d-4ae7-49d4-a7c5-ba9e7a27a855-015.txt`
- `teste/PO017/text/ea108c0e-d110-499c-8ce9-f3665dcd85f7-549.txt`

O cache em `data/index_entry_parser/editorial_region_cache/` já continha os
títulos de PO009 e PG151 como `running_header`, sem a abertura necessária para
gerar a região selecionável. Nas páginas verificadas, os hashes do cache e do
OCR atual coincidem. Essa comparação é evidência diagnóstica, nunca condição
para aceitar fontes ou bloquear descoberta. O defeito está na passagem dos
sinais locais para a seleção regional, não na ausência desses textos no OCR.

PG151/687 também explica o destino: `sed require ad numeros crassiores textui
insertos`. O localizador deve pesquisar a numeração destacada inserida no texto,
sem assumir que os números dos verbetes são as colunas PG.

## Próxima recuperação

1. Recuperar aberturas reconhecidas apenas como cabeçalhos, confirmando estrutura
   de entradas no corpo e continuidade. PO009 e PG151 são regressões positivas;
   PG060 e PO017 são controles de classificação para não confundir catálogos.
2. Executar os parsers sobre as regiões recuperadas e comparar entradas e
   referências antes/depois. A extração ainda não foi executada nesta auditoria.
3. Aplicar gramáticas de livro/capítulo e listas ordinais a PG160 e PL129.
4. Tratar catálogos e capitula como famílias próprias, preservando referências
   entre volumes/edições. Investigar os volumes sem sinais com janelas adicionais
   antes de concluir ausência de índice.

Esses alvos iniciais são mecânicos; embeddings não corrigem uma abertura que
deixou de entrar na seleção. Qualidade de destinos e completude continuam sendo
medidas separadas da presença de um volume no catálogo.

## Reprodução

```bash
.venv/bin/python scripts/audit_index_missing_volumes.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004/by_volume.csv \
  --regions data/index_entry_parser/editorial_regions_all_v2_002/sections.jsonl \
  --campaign data/index_catalog/unrepresented_regions_20261106_002 \
  --region-cache data/index_entry_parser/editorial_region_cache \
  --workers 20 --out data/index_catalog/missing_volumes_new_run
```

O diretório de saída deve ser novo. O script reutiliza reconhecimento local e
classificação existentes, preservando o resultado original do classificador
junto à triagem. Os hashes identificam a versão das evidências; não substituem
a interpretação editorial. Testes: `tests/test_index_missing_volume_audit.py`.

## Atualização: leitura integral dos 141 ainda ausentes

Após incorporar PG151/PO009, foram lidos os 98.929 OCRs dos outros 141 volumes,
com 20 processos. A revisão encontrou índices ainda fora do catálogo em sete
volumes, sobretudo entre fascículos. Ver [auditoria integral](index_missing_volumes_full_audit.md)
e o plano de recuperação; as estatísticas acima preservam a sondagem anterior.
