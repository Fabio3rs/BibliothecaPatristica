# Recuperação numérica onomástica: PO015

2026-11-07. Módulo `tools/indexing/onomastic_numeric_recovery.py`, CLI
`scripts/recover_onomastic_numeric_targets.py`. Entradas e bancos existentes são
somente leitura; a saída é um overlay SQLite independente, com WAL. Não modifica
os resolvedores compartilhados, o OCR ou o catálogo consolidado.

## Escopo e fontes

A **TABLE DES NOMS PROPRES**, *Les Trophées de Damas*, PO XV/2, ocupa os arquivos
297–299. O perfil portátil é
`docs/fixtures/index_rebuild/po015_onomastic_numeric.json`.
Os limites e a convenção página do fascículo/linha reutilizam
`docs/historico/2026/po/po015_names_catalog_vertical.md` e
`docs/data/po_fascicle_section_maps_v1.json`. O aviso da tabela anterior em293
explica a paginação do fascículo; não é apresentado como aviso exclusivo dos nomes.
Os destinos ficam no corpo físico181–292. Nenhum offset constante foi cadastrado.

O catálogo contém377 grupos de referência desta seção, correspondentes a155
entradas anteriormente extraídas. Na rodada atual,335 grupos já tinham candidatos
e42 não tinham. Os42 pertencem a30 entradas;16 destas não tinham nenhum destino.
Não confundir grupos de referências com novos nomes extraídos.

## Gramática e localização

- `98, 11, 12` é página98, linhas11e12; `74. 10` e `79 10` preservam variantes.
- Somente registros já marcados `interpreted_page_line` entram; compostos ambíguos
  e remissões textuais não são convertidos por adivinhação.
- O span da referência precisa coincidir com o OCR atual. Uma mudança pede nova
  extração, sem bloquear por simples mudança de hash em outras partes da página.
- Cabeçalhos entre colchetes fornecem âncoras. Duas páginas físicas distintas
  devem concordar com avanço de uma página editorial por arquivo, separadas por
  no máximo8 arquivos. Reinícios ou cabeçalhos contraditórios interrompem a ponte.
- Um número literal sem colchetes no cabeçalho ganha candidato quando concorda
  com a sequência. Sem número, a página fica explicitamente inferida. Extrapolação
  é limitada a um arquivo; o destino precisa ter texto principal.
- Spans, texto literal, hashes, duas âncoras e alternativas são preservados. A
  linha não precisa ser localizada para oferecer o arquivo como candidato.

## Resultado mensurado

`data/index_catalog/po015_onomastic_numeric_20261107_002/` (substitui a rodada001):

| Causa observada | Grupos | Recuperados |
|---|---:|---:|
| Número literal existente, não incluído no mapa anterior |27|27|
| Número ausente/não reconhecido no cabeçalho OCR |15|15|
| Total |42|42|

São42 links, todos novos relativamente ao catálogo consultado; nenhum vínculo
anterior é substituído. Após eventual integração,377/377 grupos terão algum
candidato, mas isso não certifica todos os nomes, a interpretação do grupo
composto de Χριστός ou cada associação semântica. Não acrescentamos entradas.

Há13 números editoriais envolvidos. Os27 literais concentram-se em21,65,69,71,
74,81,95,101e102 (nove números); os15 ausentes estão em19,103,107e114.
As variantes `74. 10` e `74, ...` pertencem ao mesmo número. A distinção é calculada sobre a referência
interpretada, não sobre a string antes da primeira vírgula.

## Conferência dirigida de fac-símiles

Foram abertas imagens reais em `teste/PO015/images/`:

| Arquivo | Página candidata | Achado |
|---|---:|---|
|PO015-197.png|19|Prologue com Damasco e Constantino; numeração suprimida no impresso.|
|PO015-281.png|103|103/273 impressos; OCR conserva título e omite os números.|
|PO015-285.png|107|Numeração suprimida; Jesus Cristo, Pedro e Paulo no texto e tradução.|
|PO015-292.png|114|114/284 impressos; OCR omite números; Severo, Nestório, Dióscoro e Eutiques no texto.|

Assim,8 grupos em103/114 têm omissão numérica OCR, enquanto7 em19/107 não exigem
reparar OCR: a ausência de número é uma convenção editorial de abertura. Esta é
revisão dirigida do assistente, não amostra cega nem certificação humana.
Os fac-símiles confirmam que não devemos chamar toda ausência numérica de falha OCR.

## Reprodução

```bash
python scripts/recover_onomastic_numeric_targets.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/po015_onomastic_numeric_proxima
```

Saídas: `relations.sqlite`, `results.jsonl`, `input_rows.jsonl`, `summary.json`,
`source_inventory.json`. Outra execução sobre as mesmas entradas e fontes produziu
o mesmo SHA256 lógico `0eeceaa843d82bcca0427dda2a0f4dc7ed4b2d7adc3096e9eb71c9792ac60de1`.
Depois de integrar os42 links, a CLI selecionará zero pendentes desta seção; isso
é idempotência por seleção, não perda da capacidade de reconstrução: para replay
da rodada acrescente `--items-manifest CAMINHO/input_rows.jsonl`. A CLI valida
identidade, texto e fonte dos registros contra o catálogo e relê os OCRs; a
presença de candidatos já incorporados não impede esse modo de reprodução.

Oito testes focados verificam listas de linhas, colchetes ausentes, páginas
suprimidas, reinício, âncora isolada, limite de extrapolação, alternativas e spans
contra fonte alterada. Todos passaram. Sem embeddings, JEV ou nova inferência.
