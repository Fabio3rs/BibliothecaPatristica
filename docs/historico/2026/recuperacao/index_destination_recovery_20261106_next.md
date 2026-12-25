# Recuperação mecânica: PL217 e cronologia de PL027

## PL217: ganho e limites

Resultados vigentes em `data/index_catalog/pl217_epistle_destinations_007/`.
Comparação de abertura isolada em `_006`; baseline anterior em `_003`.

| Medida | Antes `_003` | Depois `_007` |
| --- | ---: | ---: |
| Referências examinadas | 3.011 | 3.011 |
| Com destino candidato | 2.441 | 2.562 |
| Sem abertura reconhecida | 570 | 449 |
| Com alguma coincidência textual | 1.644 | 1.737 |
| Com coincidência textual mais longa | 795 | 842 |
| Com múltiplos arquivos | 104 | 112 |

Foram recuperados 58 itens do livro I e 21 do II; restam respectivamente 63 e 31.
Outros 42 itens foram beneficiados pelas mesmas regras. Os 2.441 itens anteriormente
atendidos continuam com candidatos; cinco mudaram o primeiro candidato no ranking.
Isso mede disponibilidade, não certificação de todas as associações.

As novas regras incluem romanos aditivos, rubricas internas classificadas como
cabeçalho no XML e cartas abreviadas por `In eundem modum`. Título de seção e
cabeçalho conflitantes geram alternativas explícitas, mas o avanço para o próximo
livro encerra a herança antiga. Esse limite descartou 67 aparentes ganhos espúrios
de uma implementação intermediária. `_004/_005` ficaram marcadas como superadas.

O novo módulo `tools/indexing/epistle_continuation_context.py` acrescenta somente
o início do arquivo físico imediatamente seguinte, com cabeçalho compatível, até
o primeiro numeral de carta ou título. Mesmo um numeral rejeitado pelo reconhecedor
de aberturas interrompe a extensão. Lacuna física, múltiplos arquivos para a mesma
página ou mudança de livro impedem esse contexto. Notas não são usadas. Cada trecho
mantém arquivo, hash e spans. O arquivo de destino continua sendo a abertura.

O texto adjacente só é consultado quando a abertura não oferece coincidência; recebe
penalidade de seis pontos e sinalização de continuidade candidata. A ablação `_006`
contra `_007` mostrou cinco novos suportes textuais, somente um mais longo, nenhum
novo destino e nenhuma mudança de primeiro candidato. Não confundir uma expressão
curta recorrente com identificação da carta.

## Amostra visual fixa

`fixed_sample.json` em `_007` preserva duas escolhas sorteadas: `Random(20261106)`,
uma entre os 58 novos itens do livro I e outra entre os 21 do livro II, listas
ordenadas por ID antes de `choice`. Revisão pelo assistente, sem alteração do parser
com base nesses dois resultados; não equivale a um conjunto humano independente.

- `Cum sedes apostolica, I,493`: índice PL217/590; destino PL214/353. O fac-símile
  confirma `CCCCXCIII` e o incipit. A numeração aditiva explica a rejeição anterior.
- `Ventilata diutius, II,88`: índice PL217/600; destino PL214/442. O fac-símile
  confirma LXXXVIII, mas a carta está abreviada por `In eundem modum`. A abertura
  LXXXIV na mesma página traz `Ventilata diutius`; o cabeçalho imprime LIB.I,
  conflitante com o livro II da seção. O resultado mantém esse conflito. A ausência
  do incipit literal em LXXXVIII é compatível com a abreviação editorial.

As duas páginas possuem os numerais esperados; uma contém o incipit literal na
própria abertura e a outra requer relação editorial. Essa amostra pequena não
estima precisão global nem cobertura do índice impresso.

## Repetir e comparar

```bash
python scripts/recover_pl217_epistle_destinations.py \
  --catalog data/index_catalog/search_candidates_002/search.sqlite --root . \
  --previous-relations data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --previous-relations data/index_catalog/pl217_epistle_destinations_003/relations.sqlite \
  --out data/index_catalog/pl217_epistle_destinations_next

python scripts/compare_index_destination_overlays.py \
  --before data/index_catalog/pl217_epistle_destinations_003/relations.sqlite \
  --after data/index_catalog/pl217_epistle_destinations_next/relations.sqlite \
  --out data/index_catalog/pl217_epistle_destinations_next/diff.json
```

Para ablação, use `--no-continuation-context` em outra saída nova. O comparador
registra itens ganhos/perdidos, mudança de ranking e suporte textual; não declara
correção editorial automaticamente. Arquivos `diff_from_003.json` e
`continuation_diff.json` preservam os comparativos executados.

## PL027 e balanço combinado

O novo localizador cronológico recuperou **2.003 dos 2.322 itens source-only** de
PL027 examinados, com 2.076 links. O mapa usa as colunas de anos, separa olimpíadas
e cronologias regnais, conserva alternativas na conversão de era e usa coincidência
lexical para ranking. Há 221 itens com rótulo normalizado encontrado e 1.054 com
alguma sobreposição de palavras; essas categorias podem se sobrepor.

Saída vigente: `data/index_catalog/pl027_chronicle_destinations_005/`.
O módulo deixa 252 anos sem mapa e 67 notações sem interpretação. A continuação
de Próspero em PL051 ainda não foi mapeada. Convenções, fac-símiles, algoritmo e
comando de reexecução estão em [PL027](../pl/pl027_chronicle_destinations.md).

União por ID do catálogo, recuperação editorial `_003`, PL217 `_007` e PL027 `_005`:

| Medida | Antes desta rodada | Depois |
| --- | ---: | ---: |
| Itens pesquisáveis | 333.249 | 333.249 |
| Itens com destino candidato | 269.050 | 271.174 |
| Itens sem destino candidato | 64.199 | 62.075 |
| Cobertura de candidatos | 80,74% | 81,37% |

Ganho líquido **2.124**, sem perda de disponibilidade de itens anteriores. Em PL027,
somando os 514 itens já atendidos no catálogo e 11 recuperados pela camada editorial,
são 2.528 de 2.836 com candidatos e 308 sem candidato. Portanto, os 319 pendentes do
novo módulo isolado não são a pendência combinada do volume. PL217 fica em 2.562 de
3.011, com 449 pendentes.

Esse denominador contém itens do catálogo experimental, não todos os verbetes
impressos dos 407 volumes. A cobertura acima não é precisão ou recall do corpus.

`combined_summary.json` em PL217 `_007` registra a união e testes de consulta para
`Ulpianus jurisconsultus`, `Cum sedes apostolica` e `Ventilata diutius`. `Ulpianus`,
referência2241, chega a PL027/245 em primeiro lugar. Todas as ligações navegáveis
dos dois bancos novos têm arquivos existentes; SQLite `quick_check` retornou `ok`.
As quatro fixtures visuais anteriores continuam no primeiro lugar. A suíte focada
conjunta passou **124 testes**. Nenhuma inferência ou alteração de banco canônico/OCR.

```bash
python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --relations-db data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --relations-db data/index_catalog/pl217_epistle_destinations_007/relations.sqlite \
  --relations-db data/index_catalog/pl027_chronicle_destinations_005/relations.sqlite \
  --query 'Ulpianus jurisconsultus' --limit 5 --candidate-limit 20
```

Não carregar as execuções superadas de PL217 `_004/_005` ou PL027 `_001–004`.
Os resultados novos já podem ser usados como candidatos; as pendências de Próspero,
notações e OCR ficam delimitadas para outra rodada, sem impedir essa consulta.
