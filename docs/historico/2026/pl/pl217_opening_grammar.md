# PL217: abertura do índice como contrato mecânico

Estudo de 2026-11-07. As imagens integrais 008, 585 e 600 foram abertas e
conferidas visualmente pelo agente nesta rodada. As entradas das outras páginas
foram processadas no OCR; não houve conferência visual integral de 3.648 entradas,
uso de modelos pagos, consulta a banco antigo ou escrita no banco canônico.

## Fontes e significado

- Folha de rosto: [OCR físico 008](../../../../teste/PL217/text/e823e215-ee67-462b-a5a3-4e6fa92cd62c-008.txt),
  [imagem](../../../../teste/PL217/images/PL217-008.png). `TOMIS QUATUOR DISTRIBUTA`
  descreve quatro tomos bibliográficos: os três primeiros contêm os regestos;
  o quarto, cartas fora do registro, sermões e opúsculos. `TOMUS QUARTUS`
  identifica este tomo. A gramática extrai quatro afirmações com spans; não
  deduz os identificadores físicos PL214–PL216 somente dessa folha.
- Abertura: [OCR físico 585](../../../../teste/PL217/text/76224dcc-209a-487f-a8c4-586ba27380fe-585.txt),
  [imagem](../../../../teste/PL217/images/PL217-585.png). `INDEX EPISTOLARUM INNOCENTII III`,
  `SECUNDUM LITTERAM INITIALEM ORDINATUS`, `PRIOR NUMERUS LIBRUM, POSTERIOR
  EPISTOLAM INDICAT`. São incipits, ordenados pela inicial: o primeiro número
  indica **livro**, o segundo **epístola**. Não é um índice onomástico nem uma
  lista de páginas; livro XV não significa volume PL015 nem tomo XV de Migne.
- Fechamento: [OCR físico 600](../../../../teste/PL217/text/76224dcc-209a-487f-a8c4-586ba27380fe-600.txt),
  [imagem](../../../../teste/PL217/images/PL217-600.png). O cabeçalho superior já diz
  `ORDO RERUM`, mas ainda há três colunas de incipits. Somente o título interno,
  abaixo dessas colunas, abre o catálogo. O parser conserva o prefixo de índice
  e exclui o catálogo seguinte. Não usa bbox aproximado para recortar imagem.

Na imagem 585, o primeiro registro parece indicar `XVI, 35`, enquanto o OCR
atual contém `XVI, 55`. O extrator preserva `55`, sem corrigir silenciosamente:
o contrato editorial pode estar correto e o valor OCR errado. Esse é um exemplo
de incerteza de fonte separada da interpretação da notação.

## Implementação Python

[pl217_opening_grammar.py](../../../../tools/indexing/pl217_opening_grammar.py) expõe:

```python
opening = analyze_opening(raw_opening, source=opening_source)
page = parse_index_page(raw_page, source=source, physical=physical, opening=opening)
bibliography = analyze_title_page(raw_title, source=title_source)
```

O detector exige título e legenda explícita num bloco editorial conhecido.
Uma menção isolada a `INDEX` ou o número do volume não ativa a gramática.
Texto ausente/corrompido continua `missing_explicit_legend`; a descoberta de uma
legenda dividida entre blocos ainda não está implementada.

A extração reutiliza `entry_parser_literal_rows.parse_page` e
`epistle_index_locators.parse_epistle_locators`. Conserva incipit, referência,
spans, hash, resíduos e propostas de continuidade. Acrescenta
`namespace=book_epistle`, `entry_kind=epistle_incipit` e componentes editoriais:

| Impresso | Série | Livro | Epístola |
| --- | --- | ---: | ---: |
| `XV, 104` | register | 15 | 104 |
| `Suppl. 121` | supplement | — | 121 |
| `Registr. ad neg. imp. 78` | imperial_register | — | 78 |
| `XIV, Append. 1` | appendix | 14 | 1 |

Essas abreviações são padrões documentados nas entradas e nas aberturas das
séries; a frase da página 585 explica especificamente o par livro/epístola.
Herança de contexto é local ao grupo de referência. Número isolado/deslocado,
romano inválido e texto desconhecido permanecem pendentes. Não são criados
destinos físicos nem aplicada junção visual não fornecida explicitamente.

## Reexecução do OCR atual, páginas 585–600

| Medida | Total |
| --- | ---: |
| Arquivos atuais processados | 16 |
| Entradas / localizadores estruturados | 3.648 |
| Série register | 3.271 |
| Supplement | 221 |
| Imperial register | 147 |
| Appendix | 9 |
| Resíduos | 48 |
| Caracteres residuais não brancos | 795 |

Páginas 585, 586 e 598 produzem respectivamente 156, 238 e 254 entradas.
As outras treze produzem 3.000, compatíveis com a etapa mecânica documentada
anteriormente. Os 3.011 registros históricos incluíam onze junções revistas:
esta execução não as presume nem depende dos seus snapshots. Portanto os 3.648
não devem ser somados ao banco antigo como entradas inéditas; as ocorrências
precisam ser reconciliadas por fonte e spans.

O intervalo completo foi conferido pelas aberturas/fechamento acima; o leitor
de página recebe o contrato e não descobre automaticamente continuidade entre
arquivos. O executor deve fornecer páginas contíguas, parar no fechamento
interno e registrar as páginas/escopos usados. Fontes corrigidas regeneram os
spans atuais, independentemente dos hashes históricos.

Validação: 75 testes passaram em `test_pl217_opening_grammar.py`,
`test_entry_parser_literal_rows.py` e `test_epistle_index_locators.py`, cobrindo
legenda, namespaces distintos, resíduos, spans e página mista. São testes de
interpretação mecânica e conservação, não certificação visual de cada verbete.
