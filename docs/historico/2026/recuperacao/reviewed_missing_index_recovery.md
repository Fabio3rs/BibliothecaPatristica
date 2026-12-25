# Recuperação mecânica de sete volumes ausentes

Execução de 2026-11-07: três estudos paralelos das aberturas e dos formatos
editoriais resultaram em gramáticas Python e seleções declarativas. Foram
processadas 28 seções em 87 arquivos OCR, com pool configurado para 20 workers
(sete tarefas por volume). Não houve inferência paga nem alteração de OCR ou
de bancos canônicos.

## Ganho incorporado

| Volume | Registros acrescentados | Material |
| --- | ---: | --- |
| PG114 | 673 | Cláusulas de autores, santos e assuntos |
| PO002 | 149 | Nomes gregos e siríacos dos mártires persas |
| PO007 | 103 | Nomes siríacos e citações bíblicas |
| PO008 | 1.701 | Nomes, palavras, manuscritos, assuntos, cânones e Bíblia |
| PO011 | 1.984 | Nomes, palavras e citações de diferentes obras/fascículos |
| PO013 | 1.044 | Nomes, palavras e citações bíblicas e patrísticas |
| PO018 | 31 | Citações bíblicas para divisões documentais nomeadas |
| **Total** | **5.685** | **28 seções** |

Um registro pode ser uma cláusula ou grupo com várias referências; não equivale
a pessoa distinta, verbete tipográfico completo ou destino físico certificado.
Todos têm referência literal, incluindo 39 remissões nominais. Os registros são
pesquisáveis no FTS do catálogo e preservam `reviewed_source_section` com título,
tipo, família, manifesto e evidências dos avisos editoriais.

Banco experimental atualizado:
`data/index_catalog/consolidated_search_20261106_001/search.sqlite`.

| Medida | Antes | Depois |
| --- | ---: | ---: |
| Registros | 380.751 | 386.436 |
| Volumes com registros | 266 | 273 |
| Registros com destino candidato navegável | 345.671 | 345.671 |
| Registros pendentes de destino | 35.080 | 40.765 |
| Links candidatos | 890.528 | 890.528 |

Esta rodada ampliou a extração. O aumento das pendências é exatamente o novo
material incorporado. A cobertura de destinos passou de 90,79% para 89,45% por
aumento do denominador, sem perda de links. Os 134 volumes ainda sem registros
não devem ser descritos como 134 volumes com índices omitidos: a auditoria
anterior também encontrou catálogos, sumários, menções incidentais e ausência de
sinais. Ver `index_missing_volumes_full_audit.md`.

## Gramáticas e evidências

- `pg114_index_grammar.md`: índices allatianos. O aviso manda procurar números
  entre colchetes no texto. Números secundários dos santos continuam explícitos,
  sem transformação indiscriminada em páginas PG.
- `po_missing_index_grammars.md`: página/linha, subscritos, notas, equivalentes
  gregos/siríacos, remissões a outros fascículos e citações bíblicas. PO011/501
  declara referências também ao tomo X; a abertura de Sargis em PO013 remete a
  partes anteriores. Avisos ficam junto das ocorrências, não apenas nesta nota.
- `po_named_index_grammar.md`: livro/cânon/página em PO008/706 e divisão/código
  documental em PO018/519. Cotas de manuscritos são proprietários e não páginas.

Os agentes conferiram fac-símiles de PG114/79,82,83,84; PO008/195,206,706;
PO011/501; PO013/110; PO018/519. Os caminhos e trechos de origem estão nos
documentos e nos três manifestos. Isso é revisão visual amostral pelo assistente,
não uma amostra humana independente para estimar precisão/recall.

## Auditoria e correções da revisão

Uma amostra fixa de duas ocorrências por seção (seed 20261107) expôs casos
adicionais antes da incorporação:

- Em PO008/210, `Isaïe moine, mort le 11 août 488 ... 458/9. p. 27 et 28`:
  datas passaram a ficar no proprietário; somente `27 et 28` no destino.
- Em PO008/717, a gramática bíblica específica recupera `Colossiens iii 6`
  e destino `139`, em vez de perder o livro e misturar versículo com página.
- Em PO013/334, `AUTRES CITATIONS` muda a classificação para citações não
  bíblicas, mesmo quando o OCR codifica esse título como cabeçalho.
- Em PO008/206, `257` pode receber rótulo `Coislin 257` com evidência da herança.
  O parêntese incompleto de `(A` já está no OCR: fica sinalizado, sem inventar `)`.

O auditor independente dos resíduos do parser contabilizou:

| Material dos blocos principais selecionados | Caracteres |
| --- | ---: |
| Total | 259.197 |
| Dentro de spans candidatos | 213.916 (82,53%) |
| Residual preservado | 45.281 (17,47%) |
| Consumo sobreposto | 0 |

Há ainda 7.563 caracteres em outros tipos de bloco. Essa classificação segue
o XML e não certifica que esses blocos sejam dispensáveis; PO008/718, por
exemplo, contém citações dentro de um bloco marcado como cabeçalho.
Há 629 ocorrências numéricas nos resíduos dos blocos principais. Não se trata
de 629 referências necessariamente omitidas.

Três pares página/seção não produziram entradas: PO007/98 e PO008/201 têm
palavras sem referências numéricas disponíveis no OCR; PO008/718 mistura
colunas e cabeçalho. Todos permanecem registrados na execução e nos resíduos.
Há 316 registros com proprietário parcial/`[ilegivel]`, conservados com flags.
Continuações, remissões e ambiguidades tipográficas também permanecem explícitas.

Validação: **92 testes passaram**, zero spans inválidos. Reexecução com um worker
e sem `--catalog` produziu metadados, contagem e auditoria idênticos à campanha
com 20 workers. Fingerprints dos itens anteriores e da relação de links foram
comparados antes/depois da incorporação e permaneceram iguais. Cada novo ID foi
encontrado no catálogo, no FTS e na fila de localização.

## Reconstrução do OCR atual

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pg114_index_sections.json \
  --plan docs/fixtures/index_rebuild/po_missing_index_sections.json \
  --plan docs/fixtures/index_rebuild/po_named_index_sections.json \
  --workers 20 \
  --out data/index_catalog/reviewed_missing_indices_rebuild
```

O diretório de saída deve ser novo. O comando não depende de um banco antigo:
relocaliza as aberturas/encerramentos literais nos OCRs correntes e recalcula
spans. Um título ausente ou repetido pede revisão do manifesto, em vez de
silenciosamente extrair outra seção. Alteração no hash do arquivo não bloqueia
a leitura. Tipos e rotas de parser desconhecidos falham explicitamente.

Saídas: `rebuild.json`, `sections.jsonl`, `coverage.json`, `unconsumed_body.jsonl`
e `extraction/{search.sqlite,summary.json,regions.jsonl,execution.jsonl,residuals.jsonl}`.
O banco mantém candidatos e FTS; JSONL conserva material residual. Parâmetros,
manifestos e fingerprints do código/fontes permitem comparar execuções.

Para produzir suplemento associado ao catálogo atual, acrescente
`--catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite`.
Esse argumento somente lê/identifica o catálogo. Incorporação é ação separada:

```bash
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/reviewed_missing_indices_rebuild/extraction/search.sqlite
```

Não incorporar cegamente duas extrações concorrentes após mudar o OCR: IDs
incluem fonte e spans, e a reconciliação deve distinguir substituição de adição.
Para uma reconstrução integral, usar somente a execução selecionada de cada
fonte. Os limites revisados e avisos editoriais devem ser preservados nos
manifestos versionáveis; as pastas experimentais são derivados regeneráveis.

Campanha incorporada:
`data/index_catalog/reviewed_missing_indices_20261107_003/`.
`integration.json` registra a verificação; `literal_review_sample.json` conserva
a seleção de amostra. As execuções preliminares desta rodada não são dependências.

Etapa seguinte concluída: [destinos físicos por seção](reviewed_index_target_links.md).
Foram ligados 5.534 destes registros a arquivos candidatos, com 11.917 links.
A extração selecionada passou a `reviewed_missing_indices_20261107_005`, após
corrigir a herança de `ibid` em 16 registros e classificar um aviso editorial
como nota, preservando todos os IDs e literais. Esse aviso explica por que os
5.685 registros incluem agora explicitamente um material que não é verbete.
Os totais da tabela acima documentam a etapa de extração antes da localização;
os números atuais e comandos reprodutíveis estão no relatório de destinos.
