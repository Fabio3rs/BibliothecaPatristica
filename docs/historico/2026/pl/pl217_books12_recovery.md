# PL217: recuperação das aberturas dos livros I e II

## Escopo e resultado mecânico

Comparação da versão `innocent-epistle-map-v2` com as relações persistidas em
`data/index_catalog/pl217_epistle_destinations_003/relations.sqlite`. O índice
está em PL217; as aberturas dos livros I e II estão sobretudo em PL214.
A execução lê somente PL214–PL217, mantém os bancos e OCR originais intactos,
e produz candidatos, não certificações de identidade das cartas.

| População | Pendentes antes | Ganharam chave com abertura | Pendentes depois |
| --- | ---: | ---: | ---: |
| Livro I | 121 | 58 | 63 |
| Livro II | 52 | 21 | 31 |
| I + II | 173 | 79 | 94 |
| Todos os registros pendentes de PL217 | 570 | 121 | 449 |

São registros do catálogo, não contagens independentes de cartas impressas.
Nenhum dos 2.441 registros anteriormente atendidos perdeu todas as suas chaves
com abertura. O mapa passou a conter 3.701 âncoras, incluindo alternativas.
O ganho adicional fora de I/II decorre das mesmas regras, aplicadas aos quatro
volumes já previstos pelo localizador. A integração e o ranking por incipit são
executados pelo recuperador de catálogo; estas contagens aferem existência de
chave `(série, livro, epístola, sufixo)`, não precisão semântica.

## Formatos recuperados e evidências

### Romanos aditivos, não erros de OCR

O validador aceitava `CDXCVI`, mas rejeitava `CCCCXCVI`, usado no impresso.
A gramática agora aceita quatro unidades aditivas em cada casa: `CCCC`, `XXXX`,
`IIII`, incluindo combinações como `CCCCXCVI`. Continua rejeitando formas
arbitrárias como `CCCCC`, `IIX`, `VV`, `IC` e `XXXXX`. O campo numérico é
interpretado; a forma e os spans originais permanecem na evidência e recebem
`additive_roman_number`.

Conferência visual em [PL214/354](../../../../teste/PL214/images/PL214-354.png):
`CCCCXCVI`, `CCCCXCVII`, `CCCCXCVIII` e `CCCCXCIX` são aberturas impressas,
respectivamente das cartas 496–499 do livro I. O
[OCR correspondente](../../../../teste/PL214/text/6c4e2a9b-7b83-4f87-bbd7-1314eff6d445-354.txt)
preserva essa grafia. Exemplos recuperados: `Potestatis apostolicæ` (I,496),
`Vitium Simoniacæ` (I,497) e `Cum nobis licet` (I,499).
A regra explica 51 dos registros recuperados de I/II; as categorias podem se
sobrepor às demais causas.

### Cabeçalhos internos tipados como `cabecalho`

O atributo do XML não distingue sempre cabeçalho corrente de título de carta.
O novo `_body_blocks` inclui cabeçalhos internos no fluxo, excluindo os que
contêm identificação corrente de livro/pontificado e números isolados de página.
Os critérios normais de numeral e rubrica continuam obrigatórios.

Exemplo de regressão real: [PL214/133](../../../../teste/PL214/text/11f07959-8431-4720-8040-ffd0a68d1f2c-133.txt),
`XXII. MEDIOLANENSI ARCHIEPISCOPO.` está em `cabecalho`, seguido de
`Pastoralis officii debitum`. O localizador antigo descartava a abertura.
Esta observação é do OCR; o fac-símile dessa página não foi revisado nesta rodada.

### Cartas abreviadas sem repetição do destinatário

Reconhecer somente rubricas em maiúsculas perdia cartas que remetem ao texto
anterior. O parser agora aceita numeral em linha própria seguido de
`In eundem modum`, ou de dateline reconhecível e fórmula editorial delimitada
(`In eundem modum`, `Cum a nobis petitur`, `Justis petentium`). Isso funciona
quando o OCR separa dateline e fórmula em blocos adjacentes.

Conferência visual em [PL214/442](../../../../teste/PL214/images/PL214-442.png),
[OCR](../../../../teste/PL214/text/50886b7a-8d6d-48e9-9477-b9546547d73e-442.txt):
LXXXIV tem rubrica `REGI FRANCORUM`; LXXXV–LXXXVIII usam `In eundem modum`
e destinatários no texto, dispensando nova rubrica. A abertura é localizada,
mas o incipit anterior não é copiado como se fosse texto literal dessas cartas.
Fica registrado `abbreviated_letter_without_repeated_recipient`.

### Conflito entre abertura da seção e cabeçalho corrente

O [início explícito do livro II, PL214/393](../../../../teste/PL214/text/005d1562-8e8a-4982-b9a4-3087752d3171-393.txt),
contém `REGESTORUM SIVE EPISTOLARUM / LIBER SECUNDUS.`. Contudo,
PL214/432–445 apresentam cabeçalhos de livro I em várias páginas.
Em PL214/442, o fac-símile confirma que `REGESTORUM LIB. I.` está no próprio
impresso: não se trata apenas de leitura incorreta do OCR.

O algoritmo mantém o destino sob a leitura literal do cabeçalho e acrescenta
alternativa sob o livro da abertura explícita, com as duas fontes e os avisos
`running_header_conflicts_with_explicit_book_title` e
`book_from_explicit_section_title`. Não altera o OCR nem declara qual leitura
editorial é canônica. Os 21 casos de âncoras alternativas restantes estão nesse
intervalo de PL214; correspondem a 17 registros recuperados do catálogo.

## Regressão importante: não propagar o título antigo indefinidamente

Uma implementação intermediária mantinha o título III quando cabeçalhos já
avançavam para V, e VII quando já indicavam VIII/IX. Isso gerou candidatos
espúrios por perda ou não reconhecimento do novo título no OCR.

A versão final encerra a autoridade herdada do título quando o cabeçalho avança
para outro livro. Um retrocesso de cabeçalho pode conservar a alternativa do
título vigente. Mudança de série, lacuna física, volume e encerramento editorial
também delimitam o contexto. O teste negativo reproduz título III → cabeçalho V
sem nova abertura e exige ausência de alternativa no livro III.

Essa correção reduziu os ganhos aparentes de 188 para 121. Os 67 descartados
não são contados como recuperação. As 849 alternativas da versão intermediária
caíram para 21; as execuções intermediárias devem ser tratadas como superadas.

## Pendências e limites

Restam 94 registros de I/II sem abertura reconhecida. Há casos de numeral
corrompido (`I.XVI.` em PL214/427), ausência de numeral esperado no OCR,
notações/atribuições do índice potencialmente divergentes e cartas com formas
não cobertas. Não se corrige um numeral apenas por estar entre outros dois,
nem se transfere um incipit entre cartas automaticamente. As referências do
índice e as aberturas continuam sendo fontes independentes a confrontar.

A amostra visual desta rodada foi dirigida ao desenvolvimento: PL214/354 e
PL214/442. Não é amostra cega para estimar Precision@K/Recall@K. Os destinos
são aberturas de carta; delimitação de toda a carta é etapa distinta.

## Reexecutar e testar

O módulo compartilhado continua sendo
[`tools/indexing/epistle_destination_map.py`](../../../../tools/indexing/epistle_destination_map.py),
consumido pelo recuperador descrito em [pl217_epistle_destinations.md](pl217_epistle_destinations.md).
Cada âncora registra hash do OCR, arquivo físico, spans e contexto de série/livro.

```bash
.venv/bin/python -m pytest -q tests/test_epistle_destination_map.py
```

Resultado desta rodada: 30 testes aprovados, incluindo numerais aditivos,
rejeições, rubricas XML internas, herança conflitante, avanço de livro,
abreviações entre blocos e regressões reais. Nenhuma chamada a API ou alteração
de banco/OCR original foi realizada.
