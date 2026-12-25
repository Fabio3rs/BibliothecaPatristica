# Candidatos de tomo e página/coluna

`tools/indexing/tome_candidates.py` recupera localizadores em listas e em prosa
analítica, mesmo quando o parser anterior concatenou mais de uma cláusula. É uma
gramática de candidatos para navegação. Não certifica o lema, não modifica OCR ou
bancos e não converte um tomo romano em volume PG/PL.

## Convenções e origem

- PL010, arquivo físico 462, nota `Numeri arabici paginas edit. Veron. ... Romani
  Operum Hilarii tomum indicant.`: unidade `page`, namespace `verona`. Fonte:
  `teste/PL010/text/df16dfcc-4a07-4c19-a107-59484f57a476-462.txt`.
- PL003, arquivo físico 807, nota `Prior nota arithmetica, charactere Romano
  descripta, indicat tomum; posterior, charactere Arabico, columnam; littera,
  columnæ partem ...`: unidade `column`. Fonte:
  `teste/PL003/text/18af8a0f-5a90-4c9e-b2bd-8cf36fc44e37-807.txt`.

Estas notas e seus limites estão registrados em
[convenções editoriais](../extracao/index_editorial_conventions.md) e
[formatos PL010/PG110](../../historico/2026/parser/index_parser_formats_editorial.md). A nota PL003 já tinha
conferência visual documentada. Esta implementação releu os OCRs, sem uma nova
certificação visual de cada referência.

## Algoritmo e contrato

```python
from tools.indexing.tome_candidates import parse_tome_candidates

result = parse_tome_candidates(
    {"entry_raw": "ACHAMOTH, æon Valentini, II, 68 B, 564 A, B, 568 A, 571 sqq.",
     "char_start": 100},
    unit="column",
    namespace="tertullian_tomes",
)
```

1. O chamador escolhe a convenção a partir da seção editorial; o scanner não
   decide se um número na prosa do corpo de obra é uma referência de índice.
2. Procura romano canônico seguido de vírgula e arábico. Aceita I, II, III e os
   outros romanos canônicos, com quebras de linha entre os componentes.
3. Consome listas numéricas adjacentes, intervalos fechados, qualificadores
   `not.`, `seq.`, `et seq.`, `sqq.`, e letras A–D somente no perfil de coluna.
   Letras seguidas por prosa, como `17 A Phoca devictus`, não são subdivisões.
4. Herda o tomo apenas em membros adjacentes dessa lista. `ibid.` pode sugerir o
   último número apenas dentro da lista, com flag própria. Qualificadores abertos
   não expandem páginas nem inventam limites. Intervalos invertidos são preservados
   com `invalid_numeric_range`, para não passar por intervalos interpretados.
5. Um novo trecho de prosa encerra a herança. Números e `ibid.` que aparecem na
   prosa seguinte permanecem em `non_locator_spans`, sem atribuição presumida.
6. Cada referência fornece `owner_raw` e `owner_span`: a cláusula candidata
   imediatamente anterior. Pontuação seguida por inicial maiúscula sugere início
   de cláusula; como pode ser abreviação, preserva também `owner_context_raw` e seu
   span completo. Nenhuma dessas heurísticas certifica a separação de verbetes.

A resposta preserva `interpreted_references`, `clauses`, `locator_groups` e os
`non_locator_spans`. Todos os spans são offsets Unicode semiabertos sobre o texto
de origem, acrescidos de `char_start`. `query_text` representa a primeira cláusula;
em entradas concatenadas, consultas por referência devem preferir `owner_raw`,
com o contexto maior como alternativa. A proveniência de arquivo/hash é anexada
pelo chamador, não inventada pelo scanner.

## Ensaio mecânico restrito

Aplicação aos blocos `texto_principal`, sem escrever fontes ou mapear destinos:

| Fonte física | Localizadores candidatos | Tomos observados | Com letra |
|---|---:|---|---:|
| PL010/462 | 21 | I, II | 0 |
| PL010/481 | 84 | I, II | 0 |
| PL010/489 | 73 | I, II | 0 |
| PL003/807 | 43 | I, II, III | 40 |

São 221 ocorrências candidatas, não 221 novas referências ou verbetes certificados.
O perfil anterior de tomo aceitava somente I/II e exigia que a entrada inteira
fosse um lema sem números seguido por um único sufixo numérico. Agora um localizador
explícito pode ser recuperado mesmo quando o restante da unidade exige revisão.

```bash
.venv/bin/python -m pytest tests/test_tome_candidates.py -q
```

14 testes passaram: listas, troca de tomo, intervalo, qualifiers, ibid local,
letras múltiplas, preposição A, cláusulas, números no proprietário, entradas sem
ponto final, exemplos reais e negativos. Não há medição de precisão/recall visual
global nesta rodada. Reaplicar a regra não exige inferência de API.
