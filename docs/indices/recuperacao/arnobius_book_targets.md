# Localizador mecânico de livros e capítulos de Arnóbio (PL005)

Implementação: `tools/indexing/arnobius_book_targets.py`.
Testes: `tests/test_arnobius_book_targets.py`.
O runner `scripts/locate_reviewed_index_sections.py` seleciona o localizador
para as seções Arnobianas declaradas pelo plano
`docs/fixtures/index_rebuild/pl005_roman_pair_sections.json`.

## Fonte e convenção

A abertura dos índices, físico 652, declara literalmente:
`NUMERUS MAJOR LIBRUM, MINOR CAPUT INDICAT.` O número romano das referências
identifica o livro; o arábico identifica o capítulo. Nenhum desses números é
tratado como número físico ou coluna da Patrologia.

O mapa é reconstruído lendo o OCR atual de PL005. Procura a abertura única
`ARNOBII AFRI / DISPUTATIONUM ADVERSUS GENTES / LIBRI SEPTEM.` (físico 361)
e o encerramento pela abertura `APPENDIX / AD ARNOBII AFRI DISPUTATIONUM ADVERSUS
GENTES:` (650). Dentro desse intervalo, reconhece os sete pares
`LIBER <ordinal> / INDEX CAPITUM.`. Os títulos resultantes são encontrados nos
físicos 361, 409, 473, 506, 544, 585 e 613; esses números são observações de
execução, não offsets usados pelo algoritmo.

Exemplos de origem:

- `teste/PL005/text/704ff34f-a767-46a5-b38a-292f7d8b74cc-410.txt`:
  `I. Hoc in loco tribui...` inicia o capítulo I do livro II.
- `teste/PL005/text/5b08503c-b647-4afb-be45-625268448386-640.txt`:
  `XXXVI. ( Oberth. XXXIX. ) Ventum est ergo...` diferencia capítulo primário
  XXXVI da numeração alternativa Oberth. XXXIX.

O fac-símile `teste/PL005/images/PL005-640.png` foi examinado nesta rodada e
confirma essa distinção e a separação entre texto principal e `COMMENTARIUS`.
O assistente principal também conferiu `teste/PL005/images/PL005-577.png`:
`Combibere, coimbibere V, 30` corresponde ao livro V, capítulo XXX; o comentário
na mesma página traz as formas `Combibere` e `coimbiberis`. É uma conferência
pontual, não uma estimativa independente de precisão.

## Algoritmo e limites

1. Identifica limites literais da obra e cada livro; exige ordem dos sete livros.
2. Encontra números romanos (ou arábicos impressos/transcritos como tais) no
   início de parágrafos do texto principal, seguidos por prosa. Numerais romanos
   malformados são rejeitados.
3. Exclui aparato e tudo após `COMMENTARIUS` em cada página. Ao começar novo
   livro numa página mista, reinicia a busca após seu `INDEX CAPITUM`.
4. Distingue números primários de `(Oberth. ...)`. Não transforma um número de
   outra edição em capítulo primário e não usa citações de capítulos no sumário.
5. Mantém sequência crescente com salto máximo de quatro capítulos. Marcadores
   rejeitados ficam registrados; o código não altera OCR para encaixá-los.
6. Para um capítulo ancorado, fornece o arquivo da abertura e todos os arquivos
   até a próxima âncora, inclusive o arquivo de transição. Isso preserva
   continuações e comentário, ao custo de candidatos adicionais explicitamente
   sinalizados. A localização essencial é o arquivo; não certifica o trecho.
7. Para marcador ausente, retorna uma faixa entre âncoras do mesmo livro, somente
   com diferença de até quatro capítulos e oito arquivos físicos. Não extrapola
   além da sequência observada. Esses parâmetros estão registrados no mapa.
8. Consome os átomos `locators` da extração, incluindo herança explícita de
   `ibid.` e listas. Preserva a evidência da herança. `seq.`, `passim` e outros
   qualificadores ficam sinalizados sem expansão ilimitada.

Scores de ranking: 0,93 para arquivo da âncora; 0,72 para os arquivos da extensão;
0,54 para intervalo delimitado com marcador ausente. Não são probabilidades.
Os spans e textos originais, nomes dos arquivos e hashes de proveniência seguem
no mapa e em cada candidato. Alterações futuras no OCR são relidas; hashes não
são bloqueios de execução.

## Execução sobre o suplemento de 7 de novembro de 2026

Fonte: `data/index_catalog/grammar_expansion_20261107_002/supplement/search.sqlite`.

| Medida | Quantidade |
| --- | ---: |
| Itens PL005 | 2.475 |
| Com pelo menos um arquivo candidato | 2.441 |
| Todos os átomos conhecidos com candidatos | 2.431 |
| Sem candidato | 34 |
| Com parte dos átomos ainda pendente | 10 |
| Átomos de referência | 2.848 |
| Átomos com candidatos | 2.803 |
| Átomos apoiados por capítulo explícito | 2.666 |
| Átomos delimitados entre capítulos | 137 |
| Links item/arquivo distintos | 6.110 |

O mapa possui 336 âncoras primárias, sete livros e 290 arquivos no inventário,
incluindo a página 650 usada apenas como fronteira. Os capítulos sem marcador
reconhecido entre âncoras são I:2,28,29,44,51; II:19,50,56; III:6; IV:25; V:22.
Não há omissão de âncora entre os capítulos reconhecidos de VI e VII.

Os 45 átomos ainda pendentes excedem a sequência de capítulos encontrada no
livro indicado: exemplos VII:52 (6 ocorrências), VII:53 (3), VI:31 (2),
III:53 (2). A causa pode ser leitura do índice, OCR ou convenção não reconhecida;
o localizador não altera números nem atribui a outro livro sem evidência.

A cobertura acima é recuperação de candidatos, não certificação de destinos,
recall de todos os verbetes impressos ou expansão completa dos qualificadores.

## Reprodução e testes

```bash
python -m pytest tests/test_arnobius_book_targets.py tests/test_roman_pair_index_grammar.py -q
```

25 testes passaram nesta rodada: 12 do localizador e 13 da gramática. Incluem
spans reais, reconstrução idêntica, livro/capítulo separados de página, todos os
arquivos de continuação, intervalos com marcador ausente, listas, `ibid.`,
qualificadores, Oberth. com espaços, comentário, numerais inválidos, ausência de
abertura e capítulos fora de alcance. Nenhuma fonte OCR ou base canônica é escrita.
