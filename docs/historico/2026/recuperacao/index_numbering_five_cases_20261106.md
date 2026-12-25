# Cinco casos de numeração sem candidato: investigação dirigida

## Resultado e limites

Os cinco exemplos da auditoria `destination_gap_audit_combined_002` foram
investigados por texto, convenções editoriais, versões anteriores de OCR e
fac-símiles. Eles correspondem a **seis itens pesquisáveis**, porque o primeiro
localizador foi dividido em dois itens pelo parser. Quatro casos têm candidato
direto apoiado pelo conteúdo e pelo impresso; o quinto tem uma alternativa forte
com divergência entre índices impressos, que permanece explícita.

Nenhuma API foi chamada; nenhum OCR ou banco original foi alterado. Os resultados
são propostas documentadas em staging, **ainda não incorporadas à seleção global**.
Portanto, não se deve subtrair seis dos 62.075 pendentes nem extrapolar a proporção
destes exemplos dirigidos para o corpus. Não constituem amostra cega de qualidade.

Artefatos vigentes: `data/index_catalog/numbering_five_cases_002/cases.json` e
`summary.json`. O perfil versionado conserva as observações visuais e seus arquivos:
[`data/numbering_gap_five_cases.json`](../../../data/numbering_gap_five_cases.json).

| Origem e leitura OCR | Convenção/problema encontrado | Destino físico proposto |
| --- | --- | --- |
| PL015/552: `1005, 36` | Coluna beneditina + número do parágrafo; divisão indevida em duas referências; marcador omitido no OCR atual do destino | PL015/029, parágrafo 36 |
| PL058/567: `167` | Paginação interna em negrito dentro do corpo, distinta do cabeçalho Migne | PL058/173, `24. Aquensis` |
| PL079/729: `502` | Impresso traz **302**; numeração interna, não cabeçalho | PL079/188 |
| PL221/635: `1388` | Impresso traz **1385**; herança do tomo CL = PL150 | PL150/695, abertura `RAYNALDI EPISTOLÆ` |
| PL074/696: `681` | Leitura visual **811**, confirmada por versões anteriores; índice paralelo aponta **614** para o assunto | PL073/475; continuação do subverbete seguinte em PL073/476; preservar alternativa numérica PL074/022 |

## PL015: duas dimensões, não dois destinos

O aviso no [arquivo 521](../../../../teste/PL015/images/PL015-521.png) explica:
`Duplex in hoc Indice adhibetur notatio arithmetica ... editionis Benedictinæ
columnas indicat, numeros posterior.` A primeira componente remete à coluna
beneditina, cujo marcador grosso aparece dentro do texto; a segunda ao número
do trecho. Não é uma lista de páginas 1005 e 36, nem página/linha.

O [arquivo 029](../../../../teste/PL015/images/PL015-029.png) contém o marcador **1005**
na coluna esquerda e **1006** na direita. Entre eles, o parágrafo **36** traz:
`sed omnis qui se exaltat, etiamsi vera dicat, offendit`. É a mesma frase do índice.
O cabeçalho físico é 1235–1236, outro sistema numérico.

O OCR atual preserva a frase e o parágrafo, mas omite os dois marcadores internos.
Em `ocr_versions.db`, a versão atual 589052 (`openai`, `gpt-5.4-mini`) não contém
1005; as versões 363401 (`gpt-5-mini`) e 964537 (`tesseract`, `migne`), entre outras,
preservam o marcador. As consultas são por volume/página e não descartam uma
versão por diferença de hash da imagem; os hashes são guardados como proveniência.

**Recuperação mecânica:** interpretar o par como uma unidade, procurar o marcador
na série beneditina e usar número do parágrafo/frase para ordenar candidatos.
No exemplo, a busca lexical da frase no corpo dos 520 primeiros arquivos encontra
somente 029. Embedding/JEV não é necessário para localizar este arquivo.

## PL058: número no corpo, inserido inclusive no meio de uma frase

O [aviso do arquivo 566](../../../../teste/PL058/images/PL058-566.png) remete aos números
grossos e às explicações das colunas 179–180 e 275. A convenção já está documentada
em [pl058_victor_numbering_analysis.md](../pl/pl058_victor_numbering_analysis.md).

No [arquivo 173](../../../../teste/PL058/images/PL058-173.png), o **167** está em negrito
entre `vide infra` e `num. 77`, no fim da coluna esquerda. Esse detalhe é relevante:
o marcador editorial foi inserido no fluxo de uma frase que também contém uma
referência; não se pode decidir sua função apenas pela palavra `infra`.

A coluna direita contém `24. AQUENSIS`, com
`Cresconius episcopus Aquensis; sed Numidis istum accenseri debere`.
O próximo marcador interno, 168, aparece depois. Nome, lugar e faixa numérica
apoiam o destino **PL058/173**. O cabeçalho Migne é 337–338; o OCR lê 339 à direita.

**Recuperação mecânica:** ampliar o mapa interno já existente para esta faixa;
conservar marcadores e números comuns como evidências distintas. A busca dirigida
142–190 encontra a combinação nome/marcador em 173. Não há motivo para peneira
vetorial neste exemplo.

## PL079: recuperar o número correto antes de avaliar o assunto

O [aviso de 718](../../../../teste/PL079/images/PL079-718.png) diz que os números remetem
às marcas grossas no texto das colunas 9–678, a primeira parte do tomo.
No [índice 729](../../../../teste/PL079/images/PL079-729.png), a primeira referência de
`Per dexteram vita æterna figuratur` é **302**, enquanto o OCR atual traz 502.

As versões 398380 (`gpt-5-mini`) e 1014396 (`tesseract`, `migne`) preservam 302;
a atual 654759 (`qwen3.5:397b-cloud`) traz 502. Não é uma regra universal para
substituir 5 por 3: a diferença foi conferida nesta ocorrência impressa.

No [arquivo 188](../../../../teste/PL079/images/PL079-188.png), o marcador **302** antecede
o parágrafo 7, que explica `per dexteram aeterna, per sinistram vero praesens
vita figuratur`. O marcador 303 aparece depois. Há, portanto, apoio numérico
e textual para PL079/188.

Como controle, procurar literalmente o **502** leva ao arquivo 302, cujo trecho
fala da remissão do pecado contra o Espírito Santo: não é suporte para atribuir
esta referência a ele. A busca lexical mais ampla também encontra 075 e 254;
254 contém o marcador 417, que é outra referência da mesma lista. Isso demonstra
por que semelhança temática não substitui a identidade da ocorrência numérica.

## PL221: herança de tomo e diferença no algarismo

O [fac-símile 635](../../../../teste/PL221/images/PL221-635.png), coluna direita, traz:
`RAYNALDUS I ... Notitia historica, CL, 1381. Raynaldi epistolae, 1385.`
O OCR atual lê 1388. A versão 511874 (`gpt-5-mini`) conserva 1385; a atual
723151 (também `gpt-5-mini`) contém 1388. A versão 706476 tem outras corrupções,
o que reforça a necessidade de preservar alternativas em vez de eleger um
modelo como correto para todas as páginas.

O contexto CL pertence à mesma entrada e direciona a busca para **PL150**.
O [arquivo PL150/695](../../../../teste/PL150/images/PL150-695.png) abre
`RAYNALDI EPISTOLÆ`, com a primeira carta `Ad clerum Atrebatensem`; o arquivo
694 ainda contém a notícia histórica e 696 continua as cartas. O cabeçalho
do destino está deteriorado e seu OCR corrente traz 1363/1364: esse OCR isolado
também prejudica o mapa. A abertura, o contexto autoral e a sequência apoiam 695.

**Recuperação mecânica:** transmitir o tomo dentro dos limites da entrada,
considerar a variante numérica apoiada no fac-símile e usar o título como âncora.
Não basta procurar 1388 em PL150: isso retornaria outra parte das cartas, no
arquivo 696, e ocultaria a divergência do índice.

## PL074: alternativa útil com conflito editorial preservado

O [índice concionatório 696](../../../../teste/PL074/images/PL074-696.png) mostra
`Orandi modus, 811. Anima purgata orandum, ibid.`. As versões Tesseract 1009026
e 1025203 e Qwen 1025294 concordam com a leitura 811; o OCR atual 1120216
(`gpt-5-mini`) lê 681. A conferência não autoriza trocar silenciosamente 811 por 614.

Entretanto, no [índice alfabético 670](../../../../teste/PL074/images/PL074-670.png), há
`Orandum purgata anima, quia in aqua turbida nihil conspicitur, 614. Orandi modus
Macarii, ibid.`. O aviso geral em [640](../../../../teste/PL074/images/PL074-640.png) remete
à numeração grossa do texto das Vitas Patrum. O material correspondente está
na parte anterior da obra, **PL073**, e não necessariamente no volume do índice.

Em [PL073/475](../../../../teste/PL073/images/PL073-475.png), sob a numeração interna 614:

- O item 10 pergunta a Macarius `Quomodo debemus orare` e apresenta sua resposta.
- O item 13 começa a comparação entre a alma e a imagem refletida na água turva.
- A frase continua no topo de [PL073/476](../../../../teste/PL073/images/PL073-476.png):
  `sic et anima, nisi purgata fuerit a cogitationibus alienis, contemplative non
  potest orare Deum`.

Assim, **475 é candidato forte para Orandi modus**; **475–476** preservam a
continuação da cláusula seguinte, Anima purgata. A identificação do assunto tem
apoio direto, mas a equivalência da referência impressa 811 com 614 é uma
**hipótese de erro editorial**, não uma correção comprovada do número impresso.

A alternativa literal 811 foi conservada: 810 aparece em PL074/021 e 812 no fim
de 022, delimitando 811 aproximadamente em 021–022. O texto de Eusebius em 022
recomenda oração contínua, mas a associação com a frase sobre água turva é muito
mais fraca. O resultado pode ser apresentado como candidato com essa ressalva.

**JEV opcional:** comparar o contexto do índice com PL073/475–476 e PL074/022,
perguntando separadamente sobre o modo de orar e a purificação da alma. O avaliador
deve citar passagens e admitir apoio parcial/ausente. Uma resposta positiva
classificaria compatibilidade temática; não provaria que 811 foi um erro de
impressão. Não é preciso embedding para reduzir esse conjunto já pequeno.

## O que generalizar primeiro

1. Mapas por série editorial, com marcadores internos e contexto de tomo/obra.
2. Localizadores compostos preservados como componentes, não listas indiscriminadas.
3. Alternativas de OCR para números e títulos, com evidência pontual e sem
   reescrever o material original.
4. Cruzamento entre índices paralelos da mesma obra e propagação explícita de `ibid.`.
5. Busca lexical nos candidatos; embeddings quando a janela ainda for ampla ou
   não houver âncora literal. JEV quando alternativas restantes precisarem de
   avaliação temática, mantendo os números e sua proveniência independentes.

Estes exemplos não demonstram a qualidade de um ranking vetorial. A amostra de
avaliação futura precisa incluir casos independentes; os presentes podem servir
como regressões dirigidas e contraexemplos de leitura numérica.

## Reexecução

```bash
python scripts/investigate_index_numbering_cases.py \
  --profile docs/data/numbering_gap_five_cases.json \
  --audit data/index_catalog/destination_gap_audit_combined_002/items.jsonl \
  --ocr-versions data/ocr_versions.db \
  --out data/index_catalog/numbering_five_cases_replay_001
```

O script exige saída nova, abre o SQLite com `mode=ro` e `query_only`, reutiliza
o leitor de blocos conhecido, separa cabeçalhos/corpo/notas e não busca em bbox
ou comentários `<notas>` do modelo. Registra spans brutos, linhas, snippets,
hashes, versões/modelos e todos os hits dos probes delimitados no perfil.
Formatos desconhecidos são abstidos, sem tratá-los como texto limpo.

**Não é um novo resolvedor geral:** as buscas são reproduzíveis, mas os candidatos
revistos são observações da investigação conservadas no perfil, não decisões
recriadas pela regex. Alterações de fonte/imagem são sinalizadas; não eliminam
automaticamente candidatos nem renovam uma conferência visual antiga. Para
avaliar ganho global, será preciso integrar propostas por ocorrência e recontar
a união com os overlays existentes.

Validação: **20 testes passaram** em `test_index_numbering_cases.py` e
`test_index_destination_gaps.py`, incluindo exclusão de coordenadas/comentários,
spans brutos, abstenção de XML desconhecido e preservação do banco e do OCR.
