# PL148: índice de capítulos regenerável a partir do OCR

Rodada de 2026-11-06. A fonte é o OCR bruto em `teste/PL148/text/`, acompanhado
dos fac-símiles. Scripts e plano são a receita de reconstrução; SQLite, JSONL e
CSV são produtos derivados. Não se exige manter uma base anterior para executar
esta extração ou localizar seus destinos.

## Resultado

- 23 entradas estruturadas nas páginas físicas 380–381, cobrindo os números
  internos I–XXIV: IX e X compartilham um resumo impresso.
- 24 aberturas de capítulos reconhecidas no corpo, entre 381 e 396.
- 23 entradas com destino candidato único; IX e X abrem no mesmo arquivo 385.
- Zero propostas com spans inválidos; zero inferências pagas ou escritas canônicas.

Os 23 registros foram incorporados ao catálogo experimental corrente. Ele passou
a 378.043 registros, 294.084 com candidatos, 83.959 sem candidatos e 792.801 ligações
item/arquivo, abrangendo 264 de 407 volumes/partes. Isso mede disponibilidade de
candidatos, não precisão global. Restam 143 volumes sem registros; dois ainda
têm sinais explícitos de região de índice: PG160 e PL129. PL148 ainda possui os
catálogos das páginas 427 e 535 por tratar; presença de registros não significa
extração completa do volume.

## Gramática e evidência

Plano: `docs/fixtures/pl148_chapter_sections.json`.
Parser: `tools/indexing/ordinal_index_formats.py`, família `section_number`.

- A tabela começa em `INDEX. CAPITULORUM` na coluna direita de 380 e termina
  antes de `APOLOGETICUS SUPER DECRETA` em 381. O corpo começa em `CAPITULA.`
  nessa mesma página e termina antes de `OBSERVATIO PHILIPPI LABBE, S. J.` em 396.
- `IX. X.` é uma ocorrência com dois números e um proprietário textual; ambos
  os marcadores de destino ficam preservados, mesmo quando levam ao mesmo arquivo.
- O OCR traz `XXIIII` em 381. A forma literal e o span permanecem intactos.
  O algoritmo propõe 23 pela contagem de uma linha entre XXII e XXIV, com as duas
  evidências e `ordinal_inferred_from_bounded_sequence`. Sem ambas as fronteiras,
  o numeral malformado permanece sem interpretação.
- A abertura `- XX. —` em 394 agora aceita o traço inicial. Antes, XX tinha
  apenas a janela candidata 393–394; depois, aponta explicitamente para 394.
- Preposições gregas elididas, como `δι'`, não são numerais malformados.

Os números identificam capítulos dentro da obra delimitada, não páginas físicas.
Os destinos são aberturas de capítulos, não uma enumeração das páginas seguintes.

## Conferência visual e regressões

Fac-símiles examinados pelo agente durante o desenvolvimento:

| Arquivo | Conferência |
|---|---|
| `teste/PL148/images/PL148-380.png` | Tabela I–XXII, com IX e X compartilhados |
| `teste/PL148/images/PL148-381.png` | Impresso XXIII/XXIV, fim da tabela, prólogo e aberturas I–III |
| `teste/PL148/images/PL148-394.png` | Abertura XX precedida por traço; XXI na coluna direita |
| `teste/PL148/images/PL148-396.png` | Abertura XXIV e encerramento antes da observação de Labbe |

Não é uma amostra humana cega nem certificação de todos os destinos. O OCR de 396
tem duplicações/fusão de colunas, inexistentes nessa forma no impresso; a abertura
continua identificável, mas o texto integral do destino não foi reparado.

A reexecução de PG031/PG065 preservou os mesmos 263 IDs e 292 pares item/arquivo,
sem perdas ou adições. Os testes incluem referência compartilhada, numeral
malformado com/sem fronteiras, citações negativas e reconstrução independente.

## Reconstrução e exportação sem banco anterior

```bash
.venv/bin/python scripts/recover_internal_index_sections.py \
  --plan docs/fixtures/pl148_chapter_sections.json \
  --root teste --workers 1 \
  --out data/index_catalog/pl148_rebuild_001
```

Use um diretório de saída novo. As entradas vêm novamente dos arquivos OCR atuais;
os planos contêm limites literais e físicos, não cópias das entradas. Se uma
correção alterar a frase usada como fronteira, o plano precisará ser atualizado.

Saídas: `entries.jsonl` com metadados, spans, incertezas e candidatos completos;
`entries.csv` com uma linha por entrada; `extraction/search.sqlite` com FTS;
`target_anchors.jsonl`, `body_manifest.jsonl`, `localization.json` e resíduos.
Os exports são produzidos depois da localização, evitando exportar estados antigos.
IDs e ordenação são determinísticos no mesmo caminho de corpus e conteúdo.
Os caminhos absolutos e hashes servem à proveniência, não exigem um banco histórico.

`--catalog` é opcional e registra a origem para uma posterior incorporação pelo
consolidador atual. Uma reconstrução independente não modifica o catálogo ativo.
Esse desacoplamento vale para todos os planos de `recover_internal_index_sections.py`;
a reconstrução completa do catálogo global ainda depende de consolidar as receitas
das campanhas anteriores. Não se afirma que todos os bancos antigos já sejam dispensáveis.

Execução incorporada: `data/index_catalog/pl148_chapters_20261106_003/`.
Reconstrução sem catálogo: `data/index_catalog/pl148_chapters_standalone_20261106_001/`.
