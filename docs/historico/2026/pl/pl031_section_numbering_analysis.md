# PL031 — Orosius e ordem editorial dos arquivos

Análise dirigida de 2026-11-06. Resultado em
`data/index_entry_parser/section_maps_pl031_001/`. Nenhum OCR ou banco de origem
foi alterado; as referências permanecem candidatas.

## Convenção e origem

O índice começa dentro do arquivo físico **645**, depois do calendário. O aviso
`Numeri crassioribus correspondent characteribus textui insertis a col. hujus
voluminis 663 usque ad 1216` identifica os números maiores inseridos no texto.
Esses números não são a paginação Migne nem os números menores citados nas notas.
O índice seguinte começa dentro de **657**, em `INDEX AUCTORUM VETERUM QUI IN
NOTIS CITANTUR, ILLUSTRANTUR`; o perfil limita a região nesse título.

O perfil `docs/data/pl031_orosius_section_map_v1.json` conserva os literais,
arquivos OCR, hashes e provas visuais. Foram examinados seis fac-símiles:
336, 428, 429, 430, 645 e 657. A revisão é dirigida, sem estimativa de precisão.

## Inversão física comprovada

| Arquivo físico | Cabeçalho impresso | Marcadores internos conferidos |
|---|---|---|
| 430 | 851–852 | 207, 208 |
| 429 | 853–854 | 209, 210, 211 |

A ordem editorial é **430 → 429**. Ordenar apenas pelo sufixo dos arquivos
inverteria a continuidade. O localizador experimental agora aceita uma ordem
editorial explícita. O construtor PL exige cobertura exata dos arquivos do
piloto, cabeçalhos literais únicos, intervalos editoriais consecutivos e hashes
das imagens conferidas. Não ordena o corpus automaticamente nem interpola páginas.

O limite de distância entre arquivos passa a usar posições nessa ordem explícita;
os caminhos físicos originais permanecem intactos. Sem perfil explícito, o
comportamento anterior é preservado. O 207 citado em uma nota de Virgílio no
arquivo429 não é usado como marcador interno.

## Resultado delimitado

| Número interno | Arquivos da janela N até N+1 |
|---|---|
| 207 | 430 |
| 208 | 430, 429 |
| 209 | 429 |
| 210 | 429 |

Cinco marcadores conferidos delimitam quatro janelas. Das **2.532 ocorrências**
disponíveis em **2.288 grupos**, **17** correspondem aos números deste piloto;
as outras **2.515** estão fora de sua faixa. Não são 17 atribuições confirmadas.

Há um conflito conhecido entre fonte e impresso: `Africa populatur a Romanis`
tem **210 no OCR**, mas **240 no fac-símile645**. O mapa mecânico encontra uma
janela para210, que não valida essa referência impressa. A ocorrência, span,
hash e leitura visual estão em `quality_findings.json`, com promoção bloqueada.
Não substituímos o número automaticamente. O `links.json` preserva o diagnóstico
mecânico original, sempre com `verified=false` e `import_ready=false`; qualquer
revisão deve considerar também a fila de qualidade.

Isso separa um defeito de fonte de um defeito de localização. Corrigir a ordem
editorial resolve a janela208; não resolve leituras numéricas incorretas do índice.

## Reexecução

```bash
python scripts/experiment_pl_section_map.py \
  --profile docs/data/pl031_orosius_section_map_v1.json \
  --survey data/index_entry_parser/global_targets_001/volumes/PL031 \
  --out data/index_entry_parser/pl031_orosius_replay_002
```

O script gera mapa, vínculos candidatos, âncoras, provas, fontes, configuração e
resumo. A revisão visual e a fila de qualidade desta rodada são evidências
separadas, não produzidas automaticamente pelo localizador. Após corrigir o OCR
do índice, reexecute sua extração antes de reaplicar o mapa. Mudanças nas provas
exigem revisão dos literais; não atualize hashes cegamente.

Próximo passo: inventariar a ordem editorial dos demais trechos de Orosius,
detectando inversões, duplicações e lacunas de cabeçalhos antes de ampliar a série.
Números em notas e marcadores marginais exigem tratamentos separados. A recuperação
do OCR permanece em fila própria.
