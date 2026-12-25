# PL217: evidências de destinos por livro e epístola

Conferência de 2026-11-06, exclusivamente de leitura. Os exemplos abaixo foram
examinados pelo assistente no fac-símile; não são uma revisão humana nem uma
amostra cega. Não houve alteração do OCR, importação canônica ou inferência paga.
As fixtures preservam caminhos existentes, hashes do texto e offsets das citações
em [pl217_destination_visual.json](../../../../tests/fixtures/pl217_destination_visual.json).

## Convenção e escopo bibliográfico

A abertura do índice, [PL217/585](../../../../teste/PL217/images/PL217-585.png), declara:
“PRIOR NUMERUS LIBRUM, POSTERIOR EPISTOLAM INDICAT.” O primeiro número indica o
livro; o segundo, a epístola. O índice organiza **incipits**, não necessariamente
nomes de pessoas ou assuntos. O mesmo incipit pode ocorrer em muitas cartas.

A folha de rosto em
[PL217/8, OCR](../../../../teste/PL217/text/e823e215-ee67-462b-a5a3-4e6fa92cd62c-008.txt)
descreve a obra em quatro tomos: os três primeiros com os regestos, o quarto com
cartas extracoleção, sermões e opúsculos. A leitura OCR dos catálogos e das
aberturas localiza livros I–V em PL214, VI–XI em PL215 e XII–XVI em PL216.
Isto não dispensa detectar os limites internos e eventuais apêndices.

O [catálogo de PL216/10](../../../../teste/PL216/text/db2ca4c9-7cbd-43dc-8c3b-fd5e066eff13-010.txt)
enumera o registro sobre o Império Romano; a abertura encontra-se em
[PL216/504, OCR](../../../../teste/PL216/text/b19079a6-c0c9-40ea-b952-3ad33bb5af01-504.txt).
O [catálogo de PL217/9](../../../../teste/PL217/text/e823e215-ee67-462b-a5a3-4e6fa92cd62c-009.txt)
indica o suplemento na coluna 9; a abertura está no arquivo físico 10.
Essas fontes de catálogo foram consultadas no OCR; não se deve confundir sua
listagem de epístolas com as aberturas do texto integral.

## Quatro correspondências conferidas nas imagens

| Ocorrência do índice | Destino físico | Evidência impressa |
|---|---|---|
| PL217/593, `Gravem dilecti. XV, 104.` | PL216/314 | Cabeçalho `REGESTORUM LIB. XV.`, abertura `CIV.`, início `Gravem dilecti`; termina antes de `CV.` na mesma página. |
| PL217/587, `Contumaciam Joannis. Registr. ad neg. imp. 78.` | PL216/548 | Abertura `LXXVIII.`, mesmo início; termina na segunda coluna antes de `LXXIX.`. |
| PL217/587, `Contra gravamina. Suppl. 121.` | PL217/91 | Marcador compartilhado `CXXI-CXXII.`, mesmo início; termina antes de `CXXIII.` na mesma página. |
| PL217/590, `Dilecta in Christo. XIV, Append. 1.` | PL216/271 | `APPENDIX AD LIBRUM XIV.`, abertura `I.`, saudação seguida de `Dilecta in Christo`; termina antes de `II.`. |

Imagens de origem:
[587](../../../../teste/PL217/images/PL217-587.png),
[590](../../../../teste/PL217/images/PL217-590.png),
[593](../../../../teste/PL217/images/PL217-593.png).
Imagens dos destinos:
[PL216/314](../../../../teste/PL216/images/PL216-314.png),
[PL216/548](../../../../teste/PL216/images/PL216-548.png),
[PL217/91](../../../../teste/PL217/images/PL217-091.png),
[PL216/271](../../../../teste/PL216/images/PL216-271.png).

Os quatro destinos não exigem expansão para outra página. Isso é uma observação
dos exemplos, não uma regra geral para cartas extensas. A presença de `CXXI-CXXII`
permite duas chaves apontarem para o mesmo texto, preservando o marcador literal.

PL216/271 é uma página mista: termina uma carta da série regular antes da abertura
do apêndice. O namespace deve mudar **na posição do título**, não no início do
arquivo. `Append. 1` não equivale à epístola regular 1 nem ao suplemento global 1.

## Contradição presente no próprio impresso

[PL215/286](../../../../teste/PL215/images/PL215-286.png) imprime `LIBER SEPTIMUS.` e,
logo abaixo, `PONTIFICATUS ANNO VIII, CHRISTI 1205.` O OCR conserva corretamente
essa contradição: não se trata de erro de reconhecimento da palavra SEPTIMUS.

O texto começa `Etsi semper inter eos`. O índice em PL217/591 registra
`Etsi semper inter, VIII, 1.`; o cabeçalho OCR de PL215/288 registra
`REGESTORUM LIB. VIII.`. Essas duas evidências sustentam o candidato ao livro VIII,
mas a leitura impressa SEPTIMUS precisa permanecer registrada como conflito.
Não corrigir a fonte nem propagar cegamente o primeiro título por toda a seção.

Fontes OCR:
[PL215/286](../../../../teste/PL215/text/f7479e28-8681-41a6-ac5f-195756cd0c40-286.txt),
[PL215/288](../../../../teste/PL215/text/f7479e28-8681-41a6-ac5f-195756cd0c40-288.txt),
[PL217/591](../../../../teste/PL217/text/76224dcc-209a-487f-a8c4-586ba27380fe-591.txt).
Somente a imagem de PL215/286 foi conferida para esta exceção; o cabeçalho vizinho
e a referência VIII,1 foram consultados no OCR.

## Algoritmo recomendado

1. Ler os quatro volumes em ordem física, mantendo offsets de cada bloco e linha.
   Reconhecer regiões de texto integral e catálogos separadamente.
2. Coletar eventos locais: abertura de livro, cabeçalho recorrente de livro,
   abertura de apêndice de livro, registro imperial, suplemento e fechamento.
   Resolver contexto com evidências anteriores e seguintes; registrar conflitos.
3. Detectar aberturas de epístola em linhas isoladas ou no início de blocos.
   Aceitar romano, sufixos `bis`/`ter` e intervalos expressos. Uma linha isolada
   `I.` é insuficiente sem contexto de série e texto subsequente. Separar marcadores
   de nota, citações editoriais e referências a outras obras.
4. Criar chaves `(série, livro opcional, epístola, sufixo)`, guardando ocorrências
   alternativas. A série é obrigatória: `regular`, `book_appendix`, `supplement`
   e `imperial_register` não compartilham o mesmo espaço numérico.
5. Localizar o incipit no trecho entre a abertura e a próxima carta. Saudação,
   destinatário e resumo podem preceder o início citado pelo índice. Normalizar
   ligaturas, caixa e diacríticos apenas para comparação; preservar o original.
6. Emitir arquivo de abertura e, se houver evidência de continuidade, os arquivos
   subsequentes até a próxima abertura. Separar “página inicial identificada” de
   “extensão integral identificada”. Falta de uma abertura não autoriza estender
   uma carta por dezenas de páginas sem sinalizar limite incerto.
7. Usar coincidência de incipit como suporte adicional e para ordenar alternativas;
   incipits repetidos não estabelecem identificação única por si mesmos.

Os exemplos fixos cobrem quatro namespaces e um conflito editorial. Servem para
regressão, não para estimar Precision@K ou Recall@K de todos os 3.011 registros.
Uma amostra independente dos resultados deve medir separadamente numeração,
correspondência textual e extensão; destinos plausíveis podem ser oferecidos como
candidatos mesmo quando alguma dessas camadas permanece incerta.

## Conferência da execução `pl217_epistle_destinations_001`

O banco complementar
`data/index_catalog/pl217_epistle_destinations_001/relations.sqlite` foi aberto
em `mode=ro`. Os quatro destinos das fixtures aparecem em **primeiro lugar e como
único candidato** para suas respectivas ocorrências. É uma checagem de regressão
dos exemplos de desenvolvimento, não uma estimativa de acerto global.

Uma quinta ocorrência foi selecionada propositalmente por não ter suporte lexical:
`Cum olim dilectus, VI, 57.`, item
`group:0029ef0dde7524d9cba2e8f5e366e8a15718071d128c305f6936b4d3b2e1d4bb`.
O resultado aponta PL215/37, com `incipit_method=not_found`.

A imagem [PL217/589](../../../../teste/PL217/images/PL217-589.png) confirma que o índice
imprime **VI, 57**. A imagem [PL215/37](../../../../teste/PL215/images/PL215-037.png) confirma
a epístola **LVII**, mas seu início é **“Fratres et coepiscopos nostros”**.
O destinatário é o arcebispo de Acerenza, e a carta trata da catedral de Matera.
Não aparece o incipit indicado pelo índice dentro dessa carta.

Portanto, a localização numérica está coerente com a referência impressa, enquanto
a identidade textual está em conflito. Esta amostra não revelou um falso marcador
produzido pelo algoritmo; revelou que obedecer à numeração do índice não basta
para garantir a identidade da carta. Não decidimos aqui a causa histórica exata
da divergência nem substituímos a referência por outra.

O mesmo índice também possui `Cum olim dilectus, VI, 89`; o OCR de PL215/56 contém
`LXXXIX` seguido desse incipit. Isso demonstra por que buscar apenas o incipit e
substituir automaticamente 57 por 89 confundiria ocorrências distintas.
PL215/56 foi consultada somente no OCR nesta conferência.

Esta quinta checagem é **direcionada a um caso de risco**, não aleatória ou cega.
O candidato pode continuar navegável como resultado numérico, preservando o aviso
de ausência de suporte lexical e a evidência da contradição. Não é um destino
certificado nem uma correção canônica.
