# Localizadores das gramáticas PG091, PL005 e PG122

Execução mecânica de 2026-11-07 sobre os 4.615 registros incorporados na
[ampliação de gramáticas](../../historico/2026/parser/index_grammar_expansion.md). Foram produzidos e
incorporados **11.705 vínculos registro–arquivo**, sem inferência, alteração de
OCR ou escrita em bases canônicas.

| Índice | Registros | Com algum arquivo | Todos os localizadores contabilizados com candidatos | Sem arquivo | Links |
| --- | ---: | ---: | ---: | ---: | ---: |
| PG091 | 1.509 | 1.486 | 1.466 | 23 | 4.511 |
| PL005 | 2.475 | 2.441 | 2.431 | 34 | 6.110 |
| PG122 | 631 | 629 | 625 | 2 | 1.084 |
| Total | 4.615 | 4.556 | 4.522 | 59 | 11.705 |

98,72% dos registros têm algum candidato. São 5.823 de 5.919 localizadores
contabilizados com candidatos; 34 registros têm cobertura parcial e 59 não têm
arquivo. Qualificadores como `seq.` e `passim` continuam sinalizados, sem expansão
ilimitada. A contagem considera os localizadores representados pelos parsers,
incluindo relações herdadas e ocorrências não interpretadas; não mede recall do
impresso. Alguns arquivos são digitalizações repetidas. Scores ordenam evidências,
não representam probabilidades, certificação de passagem ou precisão semântica.

## Convenções aplicadas

- [PG091: fólios Gudianos](gudian_folio_targets.md). Marcadores literais com
  número/lado, variantes OCR explícitas de letras e chamadas tipográficas.
  Conserva continuações, intervalos curtos delimitados e scans repetidos. Não
  estende o primeiro scan às páginas de prefácio que precedem seu reinício.
- [PL005: livro/capítulo](arnobius_book_targets.md). Sete livros delimitados
  por títulos, 336 âncoras de capítulos. Distingue numeração primária de Oberth.
  e não usa repetições do comentário como novas âncoras. As páginas do comentário
  podem continuar sendo destinos úteis dentro da extensão do capítulo.
- [PG122: números internos de Cedreno](cedrenum_internal_targets.md). Cadeias
  numéricas dominantes no corpo latino, separadas de datas, notas e paginação
  grega. O mapa inclui PG121 e PG122. Das 1.084 ligações, 982 levam a PG121 e
  102 a PG122. A interpretação das partições romanas permanece sinalizada.

As rotas usam seções identificadas, não apenas volume ou presença incidental de
números. Referências em listas preservam seus destinos distintos. Em PG122,
`ibid., II, 435` mantém a referência herdada e a explícita; números adicionais
sem interpretação comprovada ficam registrados como pendência, inclusive quando
a outra parte já tem candidato.

## Conferências e limites

Conferências visuais dos agentes e do responsável pela integração incluem:

- PG091/590: marcadores `120 a`/`120 b`; /698: `213 a` e `213 b`, este último
  ao pé da página, justificando candidato de continuação no arquivo seguinte.
- PL005/640: `XXXVI` primário e `(Oberth. XXXIX.)` alternativo.
- PL005/577: `LIBER QUINTUS`, capítulos XXX/XXXI e comentário com *Combibere*
  e *coimbiberis*, compatível com o verbete `Combibere, coimbibere V, 30`.
- PG121/30: número 22 e passagem de Assur/Nemrod, compatível com `Assur
  Nemrodi f — I, 22`; /550: marcadores 1001–1003.
- PG122/12: 1–278, 279 e 280; /89: 435 e passagem de Aaron/Samuel.

São conferências pontuais, não uma amostra humana independente para calcular
Recall@K, Precision@K ou MRR. Foram verificadas mecanicamente 6.954 evidências
literais em 867 arquivos, sem divergências de spans. O replay com um worker e
sem catálogo reproduziu a execução com pool de 20 (três tarefas de mapas).

## Pendências

`pending.csv` inclui os 59 registros sem arquivo **e** os 34 parciais, com ID,
lema, referência, fonte e diagnóstico. Não os retirar da pesquisa textual.

- PG091: 43 átomos pendentes; concentração em `264 b` (11) e `104 a` (8), além
  de números distantes da sequência. Nenhum dígito foi corrigido para encaixar.
- PL005: 45 átomos fora das sequências observadas, por exemplo VII:52/53,
  VI:31 e III:53. Podem exigir conferir OCR, índice impresso ou outra convenção.
- PG122: `II, 47` e `II, 776`; três números adicionais de `ibid.` (19, 23, 7)
  e três arábicos sem namespace herdado demonstrado (809, 1066, 1040).

Os 3.531 registros das páginas já representadas, mantidos na extração completa,
não foram incorporados novamente. O mesmo localizador funciona sobre essa
extração em modo independente; sua integração exige reconciliar ocorrências,
para não duplicar a extração anterior.

## Reprodução

O executor reaproveitado `scripts/locate_reviewed_index_sections.py` abre os
bancos de entrada somente para leitura. Reconstrói mapas do OCR atual, escreve
SQLite/WAL, mapas JSON, resultados JSONL/CSV, `pending.csv`, hashes e contagens
por seção/volume. `--catalog` é opcional para reconstrução independente.

```bash
python scripts/locate_reviewed_index_sections.py \
  --extraction data/index_catalog/grammar_expansion_20261107_002/supplement/search.sqlite \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --workers 20 --out data/index_catalog/grammar_targets_NEW

python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/grammar_targets_NEW/relations.sqlite

python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

A receita de extração anterior reconstrói o suplemento. Para localizar todas as
seções sem catálogo, usar sua `extraction/search.sqlite` e omitir `--catalog`.
Preservar código, documentos e planos versionáveis; mapas e overlays são derivados.
Os hashes descrevem versões, sem bloquear fontes cujo OCR foi corrigido.

## Efeito no catálogo

| Métrica | Antes | Depois |
| --- | ---: | ---: |
| Registros | 391.051 | 391.051 |
| Com candidato físico | 351.205 | 355.761 |
| Sem candidato físico | 39.846 | 35.290 |
| Ligações | 902.445 | 914.150 |
| Cobertura de candidatos | 89,81% | 90,98% |

Continuam 273 volumes/partes representados, sem alegação de completude do corpus.
Em `data/index_catalog/grammar_targets_20261107_001/`, `integration.json` registra
preservação dos metadados de todos os itens e dos 902.445 vínculos anteriores;
reaplicar o overlay não altera as contagens. `evidence_validation.json` registra
as verificações literais, e `validation.json`, o replay.

O replay final `grammar_targets_20261107_002/` também cobre `ibid` sem ponto;
seus resultados JSONL são idênticos aos já incorporados em `_001`, inclusive
ordem, scores, evidências e diagnósticos. Sua `validation.json` referencia a
integração original. **76 testes passaram**, incluindo os localizadores anteriores,
negativos de namespace e listas parcialmente localizadas. Documentos e planos
estão relacionados no manifesto portátil de preservação.
