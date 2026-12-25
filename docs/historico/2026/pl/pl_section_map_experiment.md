# Mapa por seção em PL058: Gennadius / notas de Elmenhorst

Investigação dirigida de 2026-11-06, somente leitura. Resultado atual:
`data/index_entry_parser/section_maps_pl_003/` (substitui os diagnósticos iniciais001–002).
Não altera OCR, bancos, localizadores de produção nem vínculos anteriores.

## Escopo e descobertas

A família PL058 tem10.466 ocorrências sob conflito de numeração interna na auditoria
global; este piloto **não resolve essa população inteira**. Escolhemos o índice
Gennadius, iniciado no arquivo604, por possuir aviso com início/fim editorial explícitos.
O perfil versionado é [`pl058_gennadius_section_map_v1.json`](../../../data/pl058_gennadius_section_map_v1.json).

O aviso604 imprime “In his indicibus revocatur lector ad numeros crassiori charactere
in nostra editione expressos, a col.979 ad col.1054.” O OCR atual lê1034 no último
número. O fac-símile foi inspecionado em resolução original; a diferença está
preservada em `proofs.json`/`visual_review.json`, sem reescrever a fonte. A coluna1054
está no arquivo531; **essa associação veio do cabeçalho observado**, não de uma
fórmula aplicada ao sufixo físico. A nova obra começa dentro531 e continua532.

O texto de Gennadius usa números internos baixos; as notas começam em97 no meio
504 e chegam a189 em531. O título494 explicita a edição de Elmenhorst. Em504 há43–44
no texto e97–98 nas notas: uma mudança de série dentro da página. O OCR ainda
classifica as notas504 como `rodape`; o perfil inclui essa região literal específica,
sem transformar todo rodapé do volume em numeração editorial.

O índice também não termina610: **nove verbetes continuam no topo611**, antes do
ORDO RERUM. O OCR os inclui em `cabecalho`, e a seleção de grupos do levantamento
global não os extraiu. A fronteira é o título ORDO no corpo, não o cabeçalho corrido.
O script respeita a fronteira e registra a limitação da entrada; não inventa os grupos
que faltam. Reexecutar a extração dessa página é necessário para incluí-los.

## O que foi medido

| Denominador / resultado | Quantidade |
|---|---:|
| Arquivos de destino lidos no piloto de notas504–531 |28|
| Números internos examinados97–189 |93|
| Números com janela mecânica entre N e N+1 |44|
| Números ambíguos |23|
| Sem limite apoiado por sequência |22|
| Bloqueados por limite visível mas ausente no OCR |4|
| Marcadores conferidos visualmente e reencontrados por literal único |9|
| Janelas com ambos os limites conferidos visualmente |6|
| Arquivos distintos dessas seis janelas |4|
| Ocorrências da extração anterior no escopo604–611 |1.946|
| Grupos distintos dessas ocorrências |837|
| Ocorrências com uma das44 janelas candidatas |769|
| Destas, com uma das seis janelas de limites conferidos |107|

As seis janelas são97,100,103,104,105,106. Os107 itens são **ocorrências do parser
ligadas ao mapa**, não107 atribuições ao verbete verificadas visualmente. As demais
38 janelas dependem apenas de números e sequências e continuam diagnósticas: as
notas citam abundantemente páginas, capítulos e fólios que podem produzir sequências
espúrias. Nenhum resultado tem `verified=true` ou `import_ready=true`.

Os marcadores99/505 e102/506 estão impressos, mas faltam no OCR. O arquivo506 contém
outro102, um fólio citado: o script bloqueia essa substituição indevida. Não interpola
os números ausentes nem reduz automaticamente uma janela de dois arquivos a um.

Foram vistos dez fac-símiles: PL058494,504–507,531–532,604,611; PL218675.
O conjunto é dirigido, não uma medição de precisão ou recall.

## Reprodução após corrigir o OCR

```bash
python scripts/experiment_pl_section_map.py \
  --out data/index_entry_parser/section_maps_pl_proxima
```

A CLI admite `--profile`, `--root` e `--survey` para outra seleção. Exige diretório
novo. Reutiliza `editorial_ocr_blocks.blocks`, descoberta de arquivos preferenciais,
`supported_sequence_nodes` e `locate_number`; não duplica resolvedores nem invoca
LLM. A leitura atual recalcula hashes e marcadores; os limites de seção e as âncoras
são reencontrados por literal único. Imagem alterada invalida a conferência; literal
ambíguo/ausente mantém o caso pendente. Âncoras com OCR alterado são marcadas
`ocr_changed`, sem atribuir ao novo OCR uma revisão visual que não ocorreu.

Quando corrigir a página **do índice**, reexecute primeiro seu parser e gere um novo
survey (`--survey CAMINHO/volumes/PL058`): o experimento recusa spans/hash antigos
como `stale_index_extraction`. Para99/102, que não possuíam literal numérico no OCR
original, registre a nova citação exata no perfil depois de conferir a correção;
não se habilita outro102 só porque passou a existir uma coincidência.

Artefatos: `map.json` por número (incluindo marcadores/spans rawXML e janelas),
`links.json` com ocorrências anteriores e candidatos, `anchors.json`, `proofs.json`,
`sources.json`, `config.json` e `summary.json`. `visual_review.json` registra a revisão
humana desta execução; o script não a fabrica em reexecuções futuras.
Os bancos originais nem sequer são abertos; o script consome snapshotsJSONL.

```bash
.venv/bin/python -m pytest -q tests/test_pl_section_map_experiment.py
```

Seis testes cobrem spans, janela entre arquivos, número ausente que coincide com
outra citação, imagem alterada, reancoragem após OCR corrigido e fronteira interna
com bloco rotulado rodapé.

## Outras famílias e próximos passos

O mecanismo compartilhado foi ampliado em `pl-section-map-v3` para limites finais
explícitos de seção. O piloto de Gennadius acima não ativa essa opção. Consulte a
[ampliação de Victor](pl058_victor_numbering_analysis.md#ampliação-v3-limites-finais-de-seção)
para o contrato `target.section_end`, provas e reexecução. A janela terminal exige
marcador inicial conferido e título seguinte literal/visual; não gera um N+1
sintético. Estatísticas `reviewed_*` incluem as bases `two_reviewed_markers` e
`reviewed_marker_and_section_end`; `section_end_bounded_numbers` discrimina a segunda.

- **PL058/Victor566:** aviso registra duplicação de55–64; requer dois segmentos,
  sem impor unicidade global. Não misturar com o presente mapa de Gennadius.
- **PL031/Orosius645–657:** aviso limita o texto às colunas663–1216. Continua
  candidato para outro perfil; não foi mapeado neste piloto.
- **PL218675, seçãoXXVIII:** imagem confirma romano=tomo e arábico=coluna.
  `ACADEMICI — Tertull.II,674 — Lactant.VI,335,360,604` exige buscar diferentes tomos
  (PL002, PL006), conservando autor/cláusula. Não existe autorização editorial para
  buscar todos os arábicos emPL218. Identidade de tomo e presença dos arquivos devem
  ser verificadas antes do vínculo; nenhuma rota entre volumes foi aplicada aqui.

Maior retorno imediato: separar os marcadores tipográficos das citações nas notas,
expandir as âncoras por amostra e recuperar os nove verbetes611 no parser. Só então
medir o ganho de mapa para a seção completa. A presença de um trecho nas notas,
por si só, não certifica que o índice o atribuiu ao lema correto.
