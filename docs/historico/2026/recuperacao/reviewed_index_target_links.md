# Destinos físicos das sete novas famílias de índices

Rodada de 2026-11-07. Os localizadores mecânicos conectam as 28 seções de
PG114, PO002, PO007, PO008, PO011, PO013 e PO018 aos arquivos OCR. A seleção
experimental conserva alternativas e proveniência; não houve inferência paga,
alteração de OCR ou promoção para bancos canônicos.

## Resultado incorporado

| Volume do índice | Registros | Com arquivo candidato | Sem candidato | Links |
| --- | ---: | ---: | ---: | ---: |
| PG114 | 673 | 666 | 7 | 1.657 |
| PO002 | 149 | 123 | 26 | 441 |
| PO007 | 103 | 103 | 0 | 156 |
| PO008 | 1.701 | 1.649 | 52 | 4.212 |
| PO011 | 1.984 | 1.922 | 62 | 3.317 |
| PO013 | 1.044 | 1.040 | 4 | 2.052 |
| PO018 | 31 | 31 | 0 | 82 |
| **Total** | **5.685** | **5.534** | **151** | **11.917** |

São 97,34% dos registros desta rodada com pelo menos um arquivo candidato.
Uma ocorrência pode conter várias referências: esse percentual não significa
que todos os seus números foram localizados, nem mede precisão ou recall.
Inclui alternativas de paginação e continuidades, com scores heurísticos.
Um dos 151 registros é um aviso editorial, agora explicitamente classificado;
assim, são 150 ocorrências de índice sem destino e um aviso sem destino aplicável.

| Catálogo experimental completo | Antes | Depois |
| --- | ---: | ---: |
| Registros pesquisáveis | 386.436 | 386.436 |
| Com arquivo candidato | 345.671 | 351.205 |
| Sem arquivo candidato | 40.765 | 35.231 |
| Links registro–arquivo | 890.528 | 902.445 |
| Cobertura de candidatos | 89,45% | 90,88% |

Os 273 volumes/partes com registros continuam sendo o denominador de volumes
representados, não uma afirmação de completude dos 407 volumes/partes do corpus.

## Convenções aplicadas e correções

- PG114: números internos entre colchetes, conforme aviso da abertura. Não
  confundir com colunas PG. Herança de `ibid` sem ponto corrigida em 16 registros,
  mantendo os literais e os IDs das ocorrências.
- PO: mapas separados por obra/fascículo e namespace. Cabeçalhos concordantes
  sustentam os números; lacunas locais permitem interpolação ou continuação
  curta sinalizada. PO011 pode remeter a PO010; PO013 a PO003.
- PO008: distinguir página, linha, livro e cânon; preservar intervalos reais
  das tabelas de manuscritos. `167, 8 à 167, 27` aponta à página 167;
  `163,27 à 164,14` às páginas 163–164. A revisão retirou 315 links da
  avaliação preliminar que confundia esses intervalos com faixas de páginas.
- PO018: títulos de documentos identificam intervalos físicos, inclusive a
  página compartilhada entre encerramento e abertura de documentos.
- Remissões nominais: normalização conservadora de `Voir`/`Vide`, apenas dentro
  da mesma seção, com evidência de cada salto; oito registros ganharam candidatos.
  Ciclos sem destino e nomes não encontrados permanecem sem link.
- PO011/501: um aviso sobre *Ammonii epistolae* havia sido extraído como verbete.
  Continua pesquisável com `entry_kind=editorial_note` e
  `source_role=editorial_notation_notice`, sem os 85 links artificiais da faixa
  editorial explicativa. A regra usa os spans dos avisos declarados no manifesto.

Os três estudos documentam algoritmos, citações das aberturas e fac-símiles
conferidos: [PG114](reviewed_pg114_targets.md),
[mapas de páginas PO](reviewed_po_page_targets.md),
[cânones e documentos PO](reviewed_po_named_targets.md).
Essas conferências são amostras visuais do assistente, não uma avaliação humana
independente de todas as ocorrências.

## Pendências delimitadas

| Causa mecânica | Registros |
| --- | ---: |
| Notação ainda não decodificada, incluindo remissões nominais | 82 |
| Número não encontrado nos mapas de fascículo PO | 55 |
| Números internos de PG114 ou remissões dos cânones sem destino | 13 |
| Aviso editorial sem destino aplicável | 1 |

Os 13 da terceira linha são sete de PG114 e seis remissões nominais de PO008.
Em PG114 persistem `8`, `9`, `17, 18`, `23` (duas ocorrências), `150`, `180`.
O excerto começa com [24]; os menores podem apontar a material não republicado.
Nenhum deles é corrigido automaticamente para outro número.

O arquivo `pending.csv` registra ID, seção, lema, referência literal, fonte e
motivo. A próxima ação deve partir dessa lista, distinguindo erro de extração,
notação e ausência de número antes de ampliar busca semântica.

## Reconstrução determinística

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pg114_index_sections.json \
  --plan docs/fixtures/index_rebuild/po_missing_index_sections.json \
  --plan docs/fixtures/index_rebuild/po_named_index_sections.json \
  --workers 20 --out data/index_catalog/reviewed_indices_rebuild

python scripts/locate_reviewed_index_sections.py \
  --extraction data/index_catalog/reviewed_indices_rebuild/extraction/search.sqlite \
  --workers 20 --out data/index_catalog/reviewed_targets_rebuild
```

As saídas devem ser diretórios novos. Ambos funcionam sem o catálogo anterior.
Os limites e avisos revisados estão nos três manifestos de extração e em
`docs/fixtures/index_rebuild/reviewed_po_target_scopes.json`; as convenções de
PG114 e documentos PO018 estão nos módulos documentados. Os mapas são relidos
do OCR atual, sem depender de offsets físicos congelados como destinos.
O pool recebe 20 workers, mas há somente três tarefas independentes de mapas.

Saídas de localização: `relations.sqlite` (WAL), três mapas JSON,
`results.jsonl`, `results.csv`, `target_sources.json`, `summary.json`, `report.md`.
Cada link acumula evidências de fonte/span, alternativas, score e incertezas.
`localization_level=ocr_page_file`; passagem e certificação permanecem separadas.
Hashes documentam versões; o leitor permite deslocamento uniforme de spans
quando os literais continuam únicos. Literais alterados exigem reextração.

Para incorporar ao catálogo experimental, extrair e localizar com
`--catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite`.
Esse argumento apenas identifica e verifica o catálogo em leitura. Primeiro
incorporar a extração com `consolidate_index_search.py add-supplement`, conforme
[procedimento de recuperação](reviewed_missing_index_recovery.md); depois:

```bash
python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/reviewed_targets_rebuild/relations.sqlite

python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

Na rodada atual foram selecionadas a extração
`data/index_catalog/reviewed_missing_indices_20261107_005/extraction/search.sqlite`
e a localização `data/index_catalog/reviewed_index_targets_20261107_002/`.
As revisões de metadados atingiram 16 heranças e um aviso, antes da ligação;
não acrescentaram nem removeram registros.

## Verificação da entrega

- 147 testes focados, incluindo negativos de troca de namespace, intervalos,
  notas, aviso editorial, remissões, conservação literal e releitura.
- 9.786 evidências literais distintas conferidas nos spans atuais, zero erros.
- 1.299 arquivos de destino existentes, com versões registradas.
- Reconstrução com um worker e sem catálogo gerou resultados logicamente
  idênticos à execução paralela (fingerprint em `validation.json`).
- `integration.json` registra conservação dos itens e links anteriores,
  variação das contagens e idempotência da incorporação.

Estas verificações demonstram integridade e reprodução mecânica. Não substituem
medições de Recall@K, Precision@K ou MRR sobre uma amostra revisada independente.
