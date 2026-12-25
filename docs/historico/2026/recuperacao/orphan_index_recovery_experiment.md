# Recuperação mecânica de páginas de índice sem região

`scripts/recover_orphan_index_regions.py` recupera **propostas de vínculo de origem**
para candidatos do parser experimental. Não localiza páginas citadas, não valida
semanticamente verbetes e não importa dados na base principal.

## Entrada e execução

A entrada é `orphan_index_pages.jsonl`, produzida por
`scripts/audit_parser_region_alignment.py`. Cada página possui caminho físico,
SHA256 e a lista exata de IDs experimentais ainda sem região. O script relê os
registros da execução original do parser usando SQLite em `mode=ro` e
`query_only=ON`. Verifica identidade física, hashes e spans antes da associação.
Não deduz paginação editorial pelo nome do arquivo.

```bash
python scripts/recover_orphan_index_regions.py \
  --orphan-manifest data/index_entry_parser/discovered_parser_region_audit_002/orphan_index_pages.jsonl \
  --parser-run 1dfc8043e93e40a1b773d32824d8364e \
  --workers 20 --max-expansion 64 \
  --experiment-db data/index_entry_parser/orphan_recovery.sqlite \
  --verbose --out data/index_entry_parser/orphan_recovery_next
```

Use um diretório de saída novo. `--volume PL205` limita o estudo e pode ser
repetido. `--max-expansion` limita a distância física até a página de entrada mais
próxima: é orçamento de exploração, não tamanho máximo de uma seção. Limites
atingidos permanecem desconhecidos. Esta CLI ainda não oferece retomada; a gravação
por volume conserva resultados parciais em caso de interrupção, mas não os reutiliza
automaticamente.

## Método e limites

1. Inventariar arquivos reais apenas dos volumes selecionados. Arquivo ausente ou
   ambíguo interrompe a continuidade; não escolher outro UUID silenciosamente.
2. Reutilizar os leitores de blocos e sinais do detector regional. Preservar o
   texto original e seus offsets. O adaptador também reconhece
   `type="texto_principal"` como variante de `tipo`, apenas para valores conhecidos.
3. Combinar título/cabeçalho com estrutura de referências: listas, citações
   aglutinadas em parágrafos, subscritos e datas de calendário. Os números continuam
   literais; `12 aug.` não vira página 12 e `47₁₂` não vira página 4712.
4. Expandir pelos vizinhos com cabeçalhos compatíveis. Uma página sem cabeçalho
   exige testemunhos compatíveis dos dois lados, ou um encerramento interno
   explícito após o trecho de continuação. Não propagar apenas por encontrar números.
5. Separar regiões dentro da página. Cabeçalho corrente `ORDO RERUM` ou `SYLLABUS`
   não apaga o final do índice; o título interno delimita a transição.
6. Reconhecer títulos de abertura distintos sob um cabeçalho corrente quando há
   subtítulo tipográfico. Usar o cabeçalho anterior como evidência de continuidade,
   sem atribuir a prosa anterior à nova seção. `MONITUM` só permanece na seção
   quando apresenta explicitamente aquele índice; outros avisos continuam fronteiras.
7. Reassociar cada candidato existente somente se seu span inteiro estiver coberto
   pela mesma região, com lacunas apenas de whitespace. Candidatos não são divididos,
   normalizados, deduplicados ou transferidos entre lemas nesta etapa.

Identidades de títulos são conservadoras. Há equivalência explícita para as flexões
atestadas `PETRI/PETRUM CANTORIS/CANTOREM`. Cabeçalhos genéricos não podem conectar
dois títulos incompatíveis através de uma cadeia. Variações não reconhecidas podem
fragmentar um índice verdadeiro; a cobertura editorial completa permanece pendente.

Aberturas são classificadas como `internal_title_candidate`,
`title_with_numbering_notice_candidate` ou `unknown_first_observed`. Nenhuma recebe
automaticamente aprovação visual. Declarações de numeração ficam ligadas à região
e à fonte em que aparecem, sem conversão para coluna Migne ou arquivo de destino.

## Artefatos e banco separado

- `manifest.json`: parâmetros, execução, versões e hashes do código/manifest.
- `pages.jsonl`: páginas consultadas, sinais, estruturas e falhas de inventário.
- `sections.jsonl`: propostas de região, limites, títulos, declarações, spans e hashes.
- `associations.jsonl`: decisão individual para cada candidato original.
- `issues.jsonl`: problemas de fonte ou de compatibilidade com a extração anterior.
- `rejected_links.jsonl`: conexões rejeitadas por conflito de títulos no agrupamento.
- `summary.json`, `report.md`, `review_sample.json`: contagens e amostra por volume.

O SQLite experimental usa WAL e escrita exclusiva pelo coordenador. As tabelas
`orphan_recovery_runs` e `orphan_recovery_volumes` mantêm execuções separadas, sem
reescrever as propostas de rodadas anteriores. O script recusa usar como saída
o banco do parser, o banco principal configurado, aliases por symlink/hardlink ou
um banco existente sem a identificação de experimento esperada.

O banco principal, `ocr_versions.db`, `tesseract.db` e os OCRs não são alterados.
Não há API, embeddings, Jev ou Codex CLI nesta execução. `verified` e `import_ready`
continuam falsos: compatibilidade de spans não é precisão de segmentação ou prova
de pertencimento editorial.

## Conferência visual dirigida

Auditorias em `data/index_entry_parser/orphan_recovery_visual_audit_001/` registram
caminhos e hashes dos fac-símiles originais e dos OCRs. Foram examinadas 15 imagens:

- PL205: abertura visual em 508; 507 ainda é poesia e 509 é continuação. A nota
  remete aos números em negrito inseridos no texto. O encerramento não foi auditado.
- PO006: índice de nomes em 712 e índice alfabético de assuntos em 713–714 são
  distintos; 715 confirma a mudança para conteúdo analítico. São páginas locais
  com linhas em subscrito. A fila original contém apenas 712; o script não transforma
  automaticamente as demais páginas auditadas em novas páginas principais.
- PG033: abertura em 828, com edição beneditina e convenções distintas para
  algarismos romanos/arábicos; final do índice no alto de 869, antes de `ORDO RERUM`.
- PL003: abertura em 807, seguida de `MONITUM`; 848 termina no meio de um verbete,
  que continua em 849, antes do `SYLLABUS RERUM` interno.

É uma inspeção dirigida para desenvolvimento, não medição cega de precisão nem
validação das páginas intermediárias ou das referências de destino.

## Validação local

```bash
python -m pytest \
  tests/test_orphan_index_recovery.py \
  tests/test_editorial_regions_experiment.py \
  tests/test_editorial_region_comparison.py \
  tests/test_index_coverage_experiment.py \
  tests/test_sermon_summary_experiment.py -q
```

Cobertura inclui gaps, ambiguidade de arquivos, fontes alteradas, hashes, proteção
dos bancos, isolamento de títulos, aberturas desconhecidas, limite operacional,
ponte sem cabeçalho, páginas mistas, subscritos, calendários e notação editorial.
As fixtures não usam API nem exigem imagens reais.

## Resultado executado em 5 de novembro de 2026

Execução final: `data/index_entry_parser/orphan_recovery_all_004/`,
ID `4d5e5ca909fd4e6f82fc2c1a4988ab5f`, com 20 workers.

| Medida | Total |
|---|---:|
| Páginas de entrada | 256 |
| Volumes | 53 |
| Arquivos examinados, incluindo vizinhos | 563 |
| Regiões propostas | 86 |
| Candidatos com vínculo regional proposto | 28.466 |
| Candidatos ainda sem vínculo | 6 |
| Regiões com abertura candidata | 21 |
| Regiões sem abertura localizada | 65 |

78 testes passaram. A auditoria adicional `evidence_audit.json` verificou 53.451
evidências literais contra 480 arquivos usados nas propostas, sem divergências de
span ou hash. Em relação à primeira rodada de desenvolvimento, 312 candidatos
ganharam vínculo e nenhum perdeu vínculo. Isso não mede a correção editorial.

Nesta execução, `remaining.jsonl` foi gerado como recorte de auditoria dos seis
candidatos restantes: PG065/640, PL045/461, PL085/533, dois em PL156/623 e
PL193/913. Incluem prosa anterior à abertura e remissões truncadas; não devem ser
forçados para dentro de uma seção nem descartados automaticamente.

O próximo trabalho é revisar os limites ainda desconhecidos e a qualidade dos
verbetes reassociados. Só então essas regiões podem sustentar reextração e
interpretação de referências com edição, tomo, página, coluna, linha ou calendário
adequados. Esta rodada não aumenta a contagem de destinos físicos resolvidos.
