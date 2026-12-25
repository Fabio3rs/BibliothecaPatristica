# Gramática de lemas gregos e localizadores com letras minúsculas

Implementação: `tools/indexing/lexical_letter_index_grammar.py`;
regressões: `tests/test_lexical_letter_index_grammar.py`;
seleção reproduzível: `docs/fixtures/index_rebuild/pg091_lexical_sections.json`.
Não usa inferência, não escreve OCR, não altera bancos canônicos e não resolve
números como colunas PG por simples associação ao volume.

## Origem da convenção e limites

Em `teste/PG091/text/c61c5555-0694-4bd8-8f43-937ede070ce9-821.txt`,
a abertura `INDICES AD AMBIGUORUM LIBRUM` explica:

> Numeri respondent foliis libri Gudiani typis grandioribus expressis.

Conferência direta em `teste/PG091/images/PG091-821.png`, em 2026-11-07,
confirma a indicação dos fólios do livro Gudiano. Portanto, `119 b` não é
interpretado como coluna PG 119. O namespace `gudian_folio_side` depende desse
aviso literal no contexto do plano. Sem ele, retorna
`number_lowercase_side_uninterpreted`; `side` guarda apenas a letra impressa,
sem presumir uma equivalência recto/verso não demonstrada.

A seção lexical II começa em `II.\nINDEX VERBORUM.` no arquivo físico 822,
termina em 829 com `ὡμολογημένως, 180 b.`, e é seguida por `ORDO RERUM`
em 830. O índice de passagens patrísticas da metade inferior de 821 possui
outra gramática e fica fora desta seleção. O fac-símile 829 foi examinado para
confirmar término e listas quebradas em várias linhas. Os fac-símiles ficam em
`teste/PG091/images/PG091-NNN.png`.

## Regras mecânicas

- Um início grego abre um lema; artigo, variantes entre parênteses e hifenização
  permanecem literalmente no proprietário, com spans no OCR original.
- Números de até quatro dígitos seguidos de `a` ou `b` compõem localizadores.
  Listas com pontos, vírgulas, `et`, `alibi`, `sæpius`/`saepius` são conservadas.
- Linhas contendo somente a continuação numérica permanecem no mesmo verbete,
  inclusive quando número e letra se separam por quebra de linha.
- Aberturas de novos lemas encerram o registro anterior. Cabeçalhos alfabéticos,
  placeholders `[ilegivel]` e texto incompatível não herdam seu proprietário.
- Letras maiúsculas, `110 q`, número final sem letra e textos latinos corridos
  não são convertidos silenciosamente em referências válidas.
- Limites de blocos são conservadores: uma referência órfã em outro bloco fica
  residual. Não se usa bbox LLM para estabelecer continuidade de colunas.
- Cada entrada guarda `owner_span`, `reference_span`, `entry_span`, átomos de
  referência com seus próprios spans e o hash da fonte. O hash é proveniência,
  não bloqueio para regeneração após corrigir o OCR.

## Resultado da seção completa

Replay com um worker, 8 arquivos, zero propostas inválidas e zero caracteres
sobrepostos entre entradas:

| Arquivo físico | Registros com referência | Átomos número/letra |
| --- | ---: | ---: |
| 822 | 181 | 255 |
| 823 | 209 | 321 |
| 824 | 197 | 315 |
| 825 | 188 | 305 |
| 826 | 153 | 247 |
| 827 | 190 | 307 |
| 828 | 195 | 311 |
| 829 | 196 | 316 |
| Total | 1.509 | 2.377 |

Esses são **registros de ocorrências em arquivos OCR**, não 1.509 verbetes
históricos únicos nem uma medição de recall contra o impresso. A comparação
visual de 824/826 e 825/827 confirmou duas repetições de digitalização:
respectivamente os mesmos impressos 1523–1524 e 1525–1526. Seus OCRs divergem
em palavras, números e cobertura. O plano documenta `repeated_scan_groups` e
cada registro afetado recebe `reviewed_repeated_printed_spread` e os arquivos
físicos relacionados. Nenhuma ocorrência é apagada ou fundida automaticamente.

A auditoria independente dos spans contabiliza 38.536 caracteres de corpo,
33.642 em candidatos e 4.894 fora deles; a maior parte desses últimos é espaço
entre linhas/indentação, além de cabeçalhos e resíduos. Há seis trechos de corpo
não interpretados (163 caracteres após aparar bordas): três proprietários
`[ilegivel]`, `ἐκφαντικός, 113 b. 137.` sem letra final e duas ocorrências de
`θεϊκῶς, 110 q. 115 b. 209 a.` em digitalizações repetidas. Onze ocorrências
numéricas permanecem fora dos registros. Essas pendências ficam explícitas,
sem impedir a disponibilidade dos demais candidatos.

Limitações: não certifica a fidelidade de cada palavra do OCR, não resolve os
fólios Gudianos para arquivos de destino, não reconstrói automaticamente
continuação entre blocos/páginas, não elimina duplicatas históricas e não usa
números do cabeçalho como destino do índice.

## Reexecução

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pg091_lexical_sections.json \
  --workers 20 --out data/index_catalog/pg091_lexical_rebuild

python -m pytest -q tests/test_lexical_letter_index_grammar.py
```

O primeiro comando cria somente staging. Para conferir reprodutibilidade, repetir
em outra pasta e comparar as ocorrências por fonte, spans e conteúdo, sem contar
os nomes das pastas de saída como conteúdo editorial. Validação desta entrega:
16 testes passaram, incluindo negativos de notação, referências quebradas,
continuação, escopos sobrepostos, placeholders e spans reais de PG091/823.
