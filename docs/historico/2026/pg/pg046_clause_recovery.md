# PG046: recuperação de cláusulas e continuidade com proveniência

Execução de 2026-11-05, `data/index_entry_parser/pg046_clause_recovery_002/`.
Trabalho de extração experimental, sem publicação, API, alteração dos OCRs ou
mutação dos bancos de origem. O parser passou a `literal-index-rows-v7`.

## Conferência do impresso e das versões

Foram examinados os fac-símiles integrais PG046/629, 631, 635 e 636, sem recortes
baseados em bbox. Nas páginas 629 e 631, os três textos que continham números
misturados ao proprietário têm separações identificáveis no impresso:

| Proprietário no OCR anterior | Estrutura literal recuperada |
|---|---|
| `ejus erga Deum dilectio. 805; os pietatis` | `ejus erga Deum dilectio` → `805;`; `os pietatis` mantém `II, 250, A;` |
| `ejus vita; 265 et seqq.; an apologiam instituerit` | `ejus vita` → `265 et seqq.;`; a cláusula seguinte mantém `271, C.` |
| `fatum series immutabilis pro certa stellarum conjunctione; 151` | Um proprietário para a lista literal `151, 152;` |

Há divergências independentes de leitura: a imagem indica **803**, em vez de
805, e **263**, em vez de 265. Tesseract da mesma imagem concorda com essas
leituras. A fonte e os números literais foram preservados; propostas visuais
separadas, com spans, hashes e versão alternativa, estão em
`numeric_repair_proposals.json`. A revisão é do assistente, não gold humano.

Reutilizou-se `scripts/audit_index_ocr_variants.py`, abrindo `ocr_versions.db` e
`tesseract.db` readonly. Em `pg046_clause_ocr_001/`: seis versões inventariadas,
quatro comparáveis por hash de imagem, duas excluídas por imagem diferente,
313 divergências, sendo 157 numéricas. Duas das quatro comparações são versões
que coincidem com o arquivo atual; não são quatro leituras independentes.
Não houve cache Tesseract adicional correspondente; as leituras Tesseract
disponíveis vieram do histórico de versões.

## Mudanças mecânicas

O perfil analítico reconhece ponto e ponto e vírgula como possíveis separadores
de localizador depois de uma referência já observada na mesma unidade e de um
novo proprietário textual. Não abre uma entrada desse modo e exclui padrões
óbvios de número de capítulo/livro. A regra continua restrita ao perfil existente;
não é uma gramática universal de prosa ou números históricos.

`et` só permanece no localizador quando introduz continuação numérica ou
`seqq.`/`sqq`. Em `Oculi ... 1058; et cur sicut columbæ, ibid.`, o `et` volta ao
texto da cláusula seguinte. Listas de referências ficam juntas; cláusulas
internas não viram automaticamente lemas independentes.

`ibid.` ganha uma relação explícita de dependência com a referência anterior
da unidade quando disponível. O estado é `requires_context_review`: nenhum
número, tomo ou edição é herdado automaticamente.

`scripts/recover_index_extraction.py` usa versões de páginas explicitamente
selecionadas. Refina os grupos sem trocar os limites das unidades, salva novos
snapshots, consolida um banco separado, classifica resíduos e monta somente
continuações com decisão e evidência visual explícitas. Cada número anteriormente
extraído deve permanecer coberto por um grupo de referência; falhas abortam a etapa.

## Entradas lógicas reconstruídas

- **Peccati causa quænam sit, II, 26 et seqq.**: dois fragmentos da página 635,
  entre colunas; a hifenização é retirada somente no texto derivado de exibição.
- **Pulchritudo corporis et membrorum Christi laudatur et mystice explanatur,
  I, 1054, D et seqq.**: fragmentos das páginas 635 e 636. `Pulchritudo quid`,
  que vem depois, não foi incluído.

Manifesto: `data/index_entry_parser/profiles/pg046_logical_continuations_v1.json`.
Cada fragmento tem fonte, spans e hashes de OCR/imagem. A montagem rejeita fontes
alteradas, imagens alteradas, uso sobreposto do mesmo fragmento e saltos para
outro volume ou página não adjacente. Nesta primeira versão, cada montagem deve
conter exatamente um grupo literal completo de referência.

O banco `structured/index.sqlite` contém `logical_entries`, `logical_fragments`,
`logical_references` e `reference_claims`. Os proprietários de referências podem
ter vários spans em arquivos distintos. Os registros físicos originais continuam
preservados. A view **`effective_reference_groups` substitui as duas referências
físicas reclamadas pelas duas relações lógicas**, evitando contagem duplicada.
Não somar os grupos físicos e lógicos diretamente.

Os exports de `structured/` continuam mostrando o estágio físico. A camada
lógica está no banco e em `logical_entries.jsonl`; não se alterou a busca nem
se publicou um índice. A leitura numérica das entradas lógicas segue não certificada.

## Comparação e conservação

| Medida nas mesmas 23 páginas | Antes | Depois |
|---|---:|---:|
| Unidades físicas candidatas | 3.780 | 3.780 |
| Grupos literais de referência | 4.479 | 4.481 |
| Ocorrências de números arábicos dentro desses grupos | 4.632 | 4.635 |
| Números anteriormente extraídos que desapareceram | — | 0 |
| Cláusulas com números arábicos no proprietário | 3 | 0 |
| Entradas lógicas montadas | 0 | 2 |
| Resíduos originais preservados na fila | 39 | 39 |
| Caracteres não brancos desses resíduos ainda não usados na montagem | 2.595 | 2.534 |

O aumento de dois grupos decorre de duas separações novas e da ampliação da
lista de Fatum, que continua um único grupo. Os 61 caracteres recuperados pela
continuidade não são referências novas: as referências já estavam nos fragmentos
finais. Um resíduo foi utilizado integralmente e outro parcialmente. As sobras
permanecem na fila com spans; os registros originais nunca são apagados.

47 unidades de PG046 receberam mudança de grupos ou metadados de dependência.
Todos os textos integrais permaneceram iguais. Os **3.011 registros de PL217
permaneceram integralmente idênticos**. `regression_audit.json` registra os números
novos e a comparação. A contagem arábica não pretende contar tomos romanos,
referências materiais individuais ou destinos.

132 testes passaram na suíte focada, incluindo 15 novos casos de regressão,
montagem entre arquivos, conservação, rollback, evidência alterada e duplicação.
O banco passou em `integrity_check` e `foreign_key_check`.

## Fila dos 39 resíduos

Classificação mecânica candidata, não diagnóstico visual de todos os casos:

| Causa proposta | Trechos | Caracteres não brancos antes da montagem |
|---|---:|---:|
| Continuidade de coluna/página | 8 | 1.433 |
| Delimitador de localizador ausente | 2 | 554 |
| Título ou declaração editorial | 4 | 127 |
| Localizador não suportado/corrompido | 5 | 120 |
| Localizador interrompido | 4 | 112 |
| Âncora numérica ausente | 2 | 89 |
| Localizador deslocado | 3 | 82 |
| Fragmento textual aberto | 1 | 45 |
| Número sem proprietário ou marcador de página | 10 | 33 |

`residual_queue.jsonl` contém causa, texto, fonte, extensão numérica e fragmentos
restantes após montagem. As contagens estimam a recorrência **somente nas 23
páginas selecionadas**, não nos 407 volumes. O maior próximo alvo é recuperar
continuações e tratar delimitadores ausentes, incluindo o grupo Psalmi em 635,
que reúne 17 tokens numéricos e não deve ser contado como um único verbete perdido.

## Contabilização independente de todos os caracteres

`source_accounting.jsonl` particiona cada arquivo físico inteiro em intervalos
contíguos, sem omissões: XML, espaços, unidades estruturadas, resíduos, outros
blocos editoriais candidatos e texto ainda não interpretado. A soma corresponde
ao comprimento original de cada arquivo.

Essa contabilização inclui **5.366 caracteres de texto ainda não interpretado**
fora dos spans de unidades/resíduos e não certifica os limites das seções. Portanto,
não se afirma que 100% do índice impresso foi recuperado. A classificação cobre
100% dos caracteres disponíveis; omissões do OCR ainda exigem comparação visual.

## Reproduzir

```bash
python scripts/recover_index_extraction.py \
  --manifest data/index_entry_parser/profiles/structured_pg046_pl217_23.json \
  --assembly-reviews data/index_entry_parser/profiles/pg046_logical_continuations_v1.json \
  --out data/index_entry_parser/pg046_clause_recovery_proxima
```

Usar saída nova. `pages/` preserva as novas versões; `selection.json` permite
reutilizá-las. `clause_changes.jsonl` conserva antes/depois; `summary.json`,
`residual_queue.jsonl`, `source_accounting.jsonl` e `logical_entries.jsonl` são
produzidos pelo script. A auditoria de regressão e as propostas visuais numéricas
desta rodada são artefatos adicionais, não gerados automaticamente pela CLI.

Consulta sem dupla contagem:

```sql
SELECT owner_kind, owner_text, literal
FROM effective_reference_groups
WHERE owner_kind = 'logical_entry';
```

Permanecem pendentes: outros fragmentos de PG046, interpretação e contexto de
referências, restauração de subdivisões A–D, correções numéricas revisadas e
validação de seções completas. O mecanismo de reconciliação OCR existente foi
reutilizado; nenhum reparador geral baseado em consenso de versões foi introduzido.
