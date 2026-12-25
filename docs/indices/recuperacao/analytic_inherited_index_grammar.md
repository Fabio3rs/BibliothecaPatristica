# Gramática analítica com herança literal

Implementação: `tools/indexing/analytic_inherited_index_grammar.py`.
Plano regenerável: `docs/fixtures/index_rebuild/pg122_analytic_sections.json`.
Testes: `tests/test_analytic_inherited_index_grammar.py`.

## Convenção documentada e limites

O início de PG122, arquivo físico 767,
`teste/PG122/text/39af1f43-4060-4d98-83b7-09d480bb3fca-767.txt`, declara:

> INDEX / IN GEORGIUM CEDRENUM.
> Revocatur Lector ad numeros grandiores textui insertos.

A seção ocupa arquivos 767–784. O arquivo 785 abre `INDEX / IN JOANNEM
SCYLITZAM.` com outra convenção; não está neste plano. Os algarismos I/II e
números arábicos de Cedreno pertencem ao sistema interno indicado pela nota;
não se declaram colunas PG nem arquivos físicos. A nota, caminho e spans são
preservados pelo executor de regiões. A conferência visual prévia de PG122/768
está descrita em `docs/historico/2026/catalogo/index_catalog_coverage_audit.md`; esta implementação foi
conferida contra o OCR atual, sem nova inferência visual ou alteração da fonte.

## Algoritmo

1. Exige seção declarada `analytic_roman_inherited`, ou título INDEX e pelo
   menos três ocorrências Romanos + vírgula + Arábicos no escopo fornecido.
2. Percorre apenas blocos `texto_principal`, na ordem do OCR; não utiliza bbox.
3. Separa cláusulas por referências terminais. Admite `I, 217`, `I, 17. 92`,
   listas `I, 814; II, 341, 456`, `ibid.` e número sem romano após vírgula.
   Referências explícitas podem vir sem vírgula antes do romano.
4. Mantém owner/reference literalmente, com offsets do texto original.
   Cada unidade é uma cláusula, não uma declaração de verbete independente.
5. `ibid.` recebe cadeia de evidências da referência anterior. Arábico sem
   romano recebe o romano anterior como hipótese explícita. Nunca altera o
   texto impresso para substituir essas relações por números inventados.
6. `ibid. 7` mantém o 7 e uma sinalização: o número adicional pode exigir
   leitura editorial. Não é descartado nem interpretado automaticamente como
   página nova. Propriedade de cláusulas iniciadas por Ejus, Mors etc. recebe
   evidência de contexto anterior como candidata, nunca fusão de lemas.
7. A preposição de `ibid., 17. A Phoca devictus...` permanece na cláusula
   seguinte. A-D só entram na referência quando seguidas de pontuação/fim.
8. Um localizador corrompido como `II, a 593.` seguido de uma nova linha de
   verbete fica residual; não é concatenado ao nome seguinte. Números que
   permaneçam dentro de owners recebem sinalização para revisão.

O algoritmo se inspira no lexer de `entry_parser_literal_rows.py`, mas não
muda seus contratos nem o parser PG046. A expansão aqui necessária admite
romanos sem vírgula precedente e impede absorção da preposição A. As relações
são independentes dos IDs do volume e da futura localização física.

## Continuação e cobertura

O estado devolvido pode ser passado à página seguinte, conservando as fontes
e spans de herança. Fragmentos sem proprietário, sobras entre colunas e finais
incompletos ficam em `residuals`. Não se juntam offsets de dois arquivos numa
string sintética. Continuação com nome truncado fica literal e marcada quando
começa em minúscula e possui contexto anterior; a relação é apenas candidata.

Sondagem completa do OCR atual, 18 páginas: **3.909 cláusulas**. Páginas 767–769,
sem registros na auditoria anterior: **631 cláusulas** (171, 233, 227). O restante
se sobrepõe a extrações existentes e deve ser reconciliado por spans; não deve
ser somado cegamente ao catálogo. O executor raiz decidirá páginas elegíveis.

Foram conservadas 168 cadeias de ibid, 25 hipóteses de romano implícito e 408
hipóteses de contexto de proprietário. 13 casos de ibid com número adicional e
10 owners com números continuam sinalizados. Não são contagens de verbetes
humanamente certificados nem medida de recall do impresso.

## PL218–PL221: reutilização delimitada

Sondagem de PL218/100 e 300, PL219/100 e 300, PL220/100 e PL221/100 mostra a mesma
sintaxe de romano+arábico em parte do material, mas não a mesma semântica:

- PL218/100 contém catálogo francês com datas, números de obras e tomos.
- PL218/300 traz autores e referências como `CXX, 105`.
- PL219/100 alterna autores, cláusulas e `ibid.`; /300 contém títulos romanos
  de subseções que não são referências.
- PL220/100 possui narrativa histórica datada; não basta ter números para
  declarar uma página como índice analítico.
- PL221/100 contém longas cadeias de cláusulas e `ibid.` entre autores.

É possível reutilizar o lexer e evidências de herança depois de declarar o
namespace por seção e preservar autores citados. Aplicar o namespace interno
de Cedreno nesses volumes seria incorreto. Nenhum plano global especulativo
foi criado para eles nesta tarefa.

## Execução

```bash
.venv/bin/python -m pytest -q tests/test_analytic_inherited_index_grammar.py
.venv/bin/python scripts/recover_reviewed_index_sections.py --help
```

O plano usa o router `analytic_inherited` do executor compartilhado. O executor
produz staging; esta gramática não abre nem modifica bancos ou arquivos OCR.
