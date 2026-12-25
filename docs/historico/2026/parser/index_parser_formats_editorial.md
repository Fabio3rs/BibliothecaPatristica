# Catálogo experimental: formatos editoriais de PL010 e PG110

Inspeção de 2026-11-05, limitada a seis OCRs. Nenhuma chamada de API, alteração do
parser ou abertura de banco foi necessária. A execução usou `parse_page` com
`profile='generic-literal-experimental'` em memória. Foram lidos os textos e
`docs/historico/2026/multimodal/alphabetical_reviewed_repairs.md`; esta rodada não conferiu fac-símiles.

## Resultado do ensaio

| Volume / arquivo físico | Candidatos | Residuais | Consumo sintático do texto elegível | Candidatos com números ainda no conceito | Namespace não suportado sinalizado |
|---|---:|---:|---:|---:|---:|
| PL010 / 462 | 19 | 5 | 33,36% | 8 | 4 |
| PL010 / 481 | 152 | 2 | 98,73% | 30 | 65 |
| PL010 / 489 | 135 | 2 | 99,15% | 29 | 58 |
| PG110 / 660 | 57 | 73 | 54,17% | 56 | 0 |
| PG110 / 662 | 93 | 7 | 99,36% | 93 | 0 |
| PG110 / 664 | 86 | 6 | 98,80% | 86 | 0 |

Essas contagens são unidades propostas por pontuação, não verbetes corretos.
Consumo sintático alto não significa cobertura editorial nem atribuição correta.
Todos os candidatos têm `unvalidated_profile`, `candidate_only` e nenhum resultado
é importável. O campo `references_raw` é uma hipótese do parser, não uma leitura
validada da referência inteira nesses formatos.

## PL010: índice analítico com tomo e edição de Verona

Fontes:

- [462](../../../../teste/PL010/text/df16dfcc-4a07-4c19-a107-59484f57a476-462.txt), linhas 88–112.
- [481](../../../../teste/PL010/text/1e64dc51-c597-4f89-9175-bda3005c7843-481.txt), linhas 6–28.
- [489](../../../../teste/PL010/text/1e64dc51-c597-4f89-9175-bda3005c7843-489.txt), linhas 6–41.

A fonte 462 muda de prosa para `INDEX RERUM ET SENTENTIARUM` no mesmo arquivo.
A nota da linha 90 declara: números arábicos são páginas da edição de Verona;
romanos indicam o tomo das obras de Hilário. A regra tem escopo de seção e não
pode ser aplicada à prosa precedente ou convertida em coluna Migne.

Padrões observados:

- Lema e comentário seguidos por `I, 519` ou `II, 525`.
- Subentradas analíticas em prosa contínua, com referências entre as frases.
- Tomo omitido em ocorrências seguintes, exigindo herança documentada e limitada.
- `ibid.`, `not.`, `et seq.`, listas separadas por ponto ou ponto e vírgula.
- Remissão abreviada `V. Beatitudo.` (481/10).
- Números finais sem ponto: `AARON consecratio. I, 519` (462/95),
  `Familiaritas malignorum quam perniciosa. 375` (481/7).
- Quebra de continuação entre blocos: `Fides ... diversis tem-` (481/36).

O perfil genérico preserva spans, texto bruto, resíduos e algumas terminações
numéricas, mas não interpreta tomo/herança nem reconhece toda a hierarquia.
Exemplo de erro observado: os lemas AARON, ABINADAB, Abominationem e ABRA foram
concatenados até `ibid.` porque as primeiras referências não terminavam com ponto.
Na página 481, uma proposta começa em `, not.` da entrada anterior e engloba
Familiaritas e Farisæa. A terminação numérica isolada não é suficiente.

Outro exemplo da fonte 489/6: `Impietas ... II, 120. Veram fidem difficile
intelligit; cur, 114. Intelligentiam non capit, 258.` pode ser separado em unidades
literais, mas é necessário preservar a vinculação das subentradas a Impietas e a
origem de uma eventual herança de tomo. Não se deve promover cada frase ao nível
de um lema independente apenas porque possui uma referência.

Próximo perfil viável: scanner de tokens de tomo/número/qualificador, delimitador
conservador de entradas e subentradas e estado explícito de tomo. Detectar primeiro
a região do índice e extrair a nota editorial; o parser atual ignora blocos `nota`.
Os casos sem pontuação e as remissões abreviadas precisam de testes próprios.

## PG110: dois formatos na página 660; glossário página/linha/Leo

Fontes:

- [660](../../../../teste/PG110/text/fc71e7ab-8ea5-4e9a-9197-0d4e455a3fb6-660.txt), linhas 7–29 e 239–312.
- [662](../../../../teste/PG110/text/fc71e7ab-8ea5-4e9a-9197-0d4e455a3fb6-662.txt), linhas 6–29 e 94–105.
- [664](../../../../teste/PG110/text/fc71e7ab-8ea5-4e9a-9197-0d4e455a3fb6-664.txt), linhas 8–39 e 43–68.

A parte inicial de 660 contém nomes e listas, por exemplo `Φερεκύδης 140.` e
`Φίλιππος βασιλεύς Μακεδονίας 181, 226, 325.`. Não há necessariamente vírgula
entre lema e primeiro número; a gramática herdada de PG069 perde esse primeiro
número ou deixa a entrada inteira residual.

A partir de 239 aparece `ΓΛΩΣΣΑΡΙΟΝ`. As linhas 243–245 dizem expressamente que o
primeiro número é página Petropolitana e o segundo é linha da mesma edição.
O texto acrescenta que as linhas dessa edição não correspondem às atuais.
O glossário inclui nomes gregos, variantes entre parênteses, traduções latinas,
construções gramaticais, `Nota`, remissões e uma série paralela `Leo`.

Exemplos:

- `ἐξαρχος 770, 9.` (662/96): página 770, linha 9 da convenção local; não duas páginas.
- `ξυλὴ 627, 3, Leo 172, 1.` (664/9): dois localizadores com namespaces distintos.
- `ἀλλάγιον 791, 8, Leo 282, 17, 806, 10, 14, Leo 294, 12, 15.` (660/288–289):
  grupos de linhas e alternância de série; números não devem ser aplanados.
- `(διμοιρία Leo 99, 13).` (662/6): parênteses envolvem lema/localizador inteiro.
- `παρακοιμώμενος ...` (664/64–68): muitas ocorrências em várias linhas físicas.

Falha concreta do perfil genérico: para `ἐξαρχος 770, 9.`, o resultado é conceito
`ἐξαρχος 770` e `references_raw='9'`. Para `ξυλὴ ...`, ele captura só o `1` final.
O texto bruto completo continua preservado; `numeric_text_before_reference_group`
sinaliza o problema. Todos os 93 candidatos de 662 e 86 de 664 têm essa advertência.
A ausência da flag específica `unsupported_editorial_namespace` em PG110 não
significa suporte: o detector só reconhece namespace no fim do conceito, enquanto
`Leo` aqui é seguido por um número antes da vírgula capturada.

Próximo perfil viável: reconhecer primeiro o início da referência pelo primeiro
número após o lema, conservar a sequência inteira como grupo literal, e só depois
interpretar página/linha com uma gramática específica e estado de série. O perfil
precisa conservar traduções, variantes, palavras gregas minúsculas e qualificadores.
A flag atual de começo minúsculo é uma heurística inadequada como juízo editorial
para lemas gregos; deve continuar sendo apenas uma advertência.

## Testes e consequência para execução em lote

`tests/test_entry_parser_formats_editorial.py` executa as seis páginas reais e
quatro exemplos mínimos: spans verificáveis, texto preservado, referências sem
mapeamento de destino, isolamento do perfil, sinalização dos localizadores não
suportados e preservação de linhas sem ponto como resíduos.

```bash
.venv/bin/python -m pytest tests/test_entry_parser_formats_editorial.py -q
```

Resultado nesta revisão: **10 testes passaram**. Esses testes verificam segurança
e rastreabilidade; não certificam a correção da extração desses formatos.

É viável processar em paralelo para inventariar candidatos em outro banco, desde
que o perfil e as advertências sejam armazenados. Para avaliação aleatória,
amostrar separadamente candidatos sem advertência numérica, com advertência,
residuais e transições de seção. Nenhuma dessas páginas justifica importação
mecânica pelo perfil genérico atual. A revisão deve incluir OCR e fac-símile e
não usar o consumo sintático de 99% como critério de aprovação.
