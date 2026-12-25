# Candidatos de páginas PO com detalhe opcional

Implementação: `tools/indexing/po_locator_candidates.py`, versão
`po-locator-candidates-v1`. A página física é o objetivo inicial da navegação;
linha, nota ou subscrito incertos não impedem apresentar um destino candidato.
O módulo não altera OCR, bases nem registros canônicos e não executa inferência.

## Convenções e origem

- PO022, arquivo físico 313: «Cette table et les suivantes renvoient à la
  pagination placée entre crochets.» Texto em
  `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-313.txt`.
  O perfil existente `data/index_entry_parser/profiles/po022_bracketed_pilot.json`
  delimita índices 313–318 e corpo 213–312. Outros fascículos do volume possuem
  paginações reiniciadas: não ampliar esse escopo com base apenas no volume.
- PO015, arquivos físicos 297–299, índices de nomes: grupos separados por ponto
  e vírgula e detalhes separados por vírgula. Exemplo de Aaron em 297:
  `28, 2; 34, 1; 50, 2; 78, 12; 79, 10; 83, 12.` A nota da tabela bíblica
  em 293 explica a paginação entre colchetes. O catálogo existente PO015 contém
  a delimitação do fascículo e as conferências anteriores.
- A nota de PO022 comprova o namespace de paginação; não certifica isoladamente
  o significado dos subscritos. Comentários automáticos em `<notas>` não são
  utilizados como declaração editorial.

As convenções já constam em [formatos PO](../parser/index_parser_po_bounds.md) e
[formatos adicionais](../parser/index_parser_po_additional_formats.md). Esta alteração
reutiliza essas evidências e os OCRs atuais; não realizou nova certificação visual.

## Algoritmo de extração

`parse_po_locators(raw, notation, base=0)` recebe somente a parte de referências
materiais de uma entrada já separada. Não deve receber linhas bíblicas completas,
pois os números da coluna esquerda são capítulos/versículos.

`notation="page_line"`:

1. Separar grupos por `;` fora de parênteses.
2. Preservar o primeiro número como página-base e seu span literal.
3. Preservar o restante como detalhe. Listas de linhas decrescentes ou separadores
   ausentes geram ressalvas, mantendo a página-base como candidata.
4. Remissões entre parênteses não criam páginas adicionais: `Πτολεμαῖος 9ᵃ`
   permanece anotação em `98, 11, 12 (cf. Πτολεμαῖος 9ᵃ)`.

`notation="page_subscript"`:

1. Reutilizar a gramática `TOKEN` do parser PO para números com subscritos Unicode,
   underscores e notas. `29₈`, `29_8`, `66 n. 3` produzem páginas 29, 29 e 66.
2. Preservar repetições como ocorrências distintas.
3. Extrair os dois extremos explícitos de `69_13-70_1`. Não inventar extremos
   ausentes nem expandir automaticamente todas as páginas intermediárias.
4. Em `61,12`, que pode ser subscrito danificado, conservar página-base 61,
   detalhe literal e `ambiguous_comma_detail_or_page_list`. Não criar página 12.
5. Caudas não reconhecidas ficam em `residuals`; não procurar números soltos na
   prosa residual. Isso protege notas, remissões e explicações.

Cada candidato conserva `raw`, `char_start`, `char_end`, `page_span`,
`detail_raw`, `warnings` e `verified=false`. Os offsets são de caracteres Python
no OCR original: `base` deve ser o início do grupo nesse arquivo. O módulo não
corrige nomes, não mescla verbetes e não certifica a associação entre nome e referência.

## Algoritmo de localização

`locate_po_candidates(series, number)` recebe a série produzida pelo existente
`build_header_series`, com escopo de fascículo. Reutiliza os candidatos apoiados
por sequência e inclui também os marcadores literais entre colchetes sem apoio
vizinho. Esses recebem `literal_marker_without_sequence`, abaixo dos candidatos
`sequence_supported_marker` no ranking. Todos os arquivos alternativos continuam
visíveis, inclusive se um candidato tem suporte melhor. Não existe interpolação
pelo sufixo físico do arquivo.

A falta de sequência era um filtro de certificação aplicado à recuperação. Agora
é uma diferença de força da evidência; um cabeçalho literal em escopo apropriado
pode ser pesquisável mesmo sem vizinhos suficientes.

## Integração

No survey, selecionar a notação por seção/perfil documentado; nunca aplicar
`page_line` a todas as vírgulas de PO. Para PO022, substituir a exigência de
`page_raw` completamente normalizado por `parse_po_locators` com
`page_subscript`. Para o catálogo PO015, usar `page_line` nas referências
separadas por `;`. Encaminhar os números para a série do fascículo e incluir
candidatos fracos no catálogo navegável, preservando as advertências da unidade
original (segmentação, nome incompleto, etc.).

Se o localizador usar outro formato de mapas, adaptar `page` à sua entrada
numérica; não tratar `detail_raw` como outro número de página. As famílias fora
desses perfis devem escolher uma notação com evidência local antes da aplicação.

## Medição local, 2026-11-06

Releitura das seis páginas PO022, reutilizando `parse_po_page` e o perfil
bracketed existente:

| Arquivo | Entradas | Páginas-base candidatas | Com arquivo candidato | Resíduos de localizador |
|---|---:|---:|---:|---:|
| 313 | 51 | 207 | 194 | 0 |
| 314 | 44 | 145 | 140 | 0 |
| 315 | 72 | 160 | 152 | 2 |
| 316 | 69 | 71 | 63 | 3 |
| 317 | 42 | 70 | 65 | 0 |
| 318 | 20 | 21 | 19 | 0 |
| Total | 298 | 674 | 633 | 5 |

Nessa série os marcadores sem sequência não acrescentaram arquivos: os 633 já
possuíam suporte. O ganho de política é disponibilizar a página-base apesar de
subscrito, nota, intervalo aberto ou detalhe incerto. Não se trata de 674
referências visualmente confirmadas; a página 316 ainda possui pontuação muito
ambígua e listas cujo restante permanece sem interpretação. Também não se deve
somar essas contagens a execuções anteriores das mesmas ocorrências.

Validação: 57 testes passaram em `tests/test_po_locator_candidates.py`,
`tests/test_entry_parser_po.py` e `tests/test_po_section_map_experiment.py`.
Os novos testes cobrem notas sem páginas espúrias, remissões com superscritos,
parênteses com `;`, subscritos, intervalos entre páginas, duplicações, spans
reais de PO022 e a lista de Aaron/nota de Alexandre em PO015/297.
