# Ordem de leitura e concordância do OCR siríaco

A questão principal é se a divergência entre o OCR regional e a referência histórica
se origina na direção do texto, no recorte ou na própria transcrição.
As medidas abaixo descrevem concordância entre duas leituras sujeitas a erro.

## Reprodução

Executar da raiz, com os caminhos originais dos PNG e um destino novo por comando.

```bash
input=.work/benchmark-reclassify-po-v1/candidates.jsonl
dir=$(mktemp -d)
cli=./tools/ocr/cli/ocr-rtl-benchmark.cpp
export OMP_THREAD_LIMIT=1

"$cli" "$input" --profile syr --out "$dir/cache"
"$cli" "$input" --profile syr --rerun --sample 200 --out "$dir/ocr"
"$cli" "$input" --profile syr --replay "$dir/ocr/samples.jsonl" --out "$dir/replay"
./tools/ocr/tests/rtl.cpp
```

Os perfis previstos são `syr`, `ara` e `heb`. O programa exige uma correspondência ICU
com o ID histórico e o bloco da referência original. Na PO, todos os 12 testes
de hebraico vieram do OSD e ficaram sem par elegível. O controle árabe forneceu
1.311 pares mensuráveis. A análise consulta `--versions data/ocr_versions.db`
e `--index data/patristic_indices.db` em modo somente leitura. As duas modalidades
de reconstrução usam `--db pdfocr-idiomas.sqlite3`. O arquivo `summary.json`
marca a conclusão. Os resultados intermediários podem ficar parciais em caso de erro.

## Comparações com o histórico

Foram encontrados 6.790 pares para o modelo siríaco. Em 375 o candidato ficou sem letras
após normalização. Todos esses grupos tinham decisão original `keep`. Os 6.415 pares
restantes incluem os 3.814 grupos pendentes elegíveis pela política B.

O escore `fit` procura o intervalo da referência que minimiza a distância de Levenshtein
para o recorte inteiro. Calcula 1 menos essa distância dividida pelo comprimento do recorte.
Prefixo e sufixo da referência são livres. A programação dinâmica considera todos os inícios
e fins e dispensa âncoras. Em empate escolhe o primeiro fim. O limite é de oito milhões de
células por par. A pontuação pode subir por coincidência, principalmente em recortes curtos.

- `direction.tsv` compara ordem nativa, inversão completa, inversão dos grafemas por linha,
  das palavras por linha, dos grafemas dentro das palavras e da sequência das linhas.
  O ICU segmenta grafemas antes da inversão. As transformações servem apenas ao diagnóstico.
- `normalization.tsv` compara N0 original, N1 NFC, N2 NFKD, N3 letras com case folding,
  N4 NFKD com case folding e espaços normalizados e N5 como N4 sem espaços.
  Em N4 e N5 preservam-se letras e descartam-se marcas combinantes, pontuação, dígitos
  e controles direcionais. A análise de direção e os controles usam N5.
- `alignment.tsv` guarda índices de pontos de código N5 no intervalo [start,end).
  Esses índices não são offsets UTF-8 do XML. O vizinho é o melhor entre os demais
  blocos de escrita dominante compatível da mesma página. Valor −1 indica ausência.
- `negative-controls.tsv` inclui os demais blocos elegíveis da página, embaralhamentos
  do candidato e controles de outra página com extensão da referência dentro de 10%.
  Para os últimos, a classificação bibliográfica usa páginas estritamente internas
  a um único intervalo físico delimitado por start_file e end_file. Os intervalos
  são hipóteses do índice. Uma citação repetida pode aparecer em mais de uma obra.
- `characters.tsv` contabiliza os pontos de código por par, incluindo referências repetidas.
  `character-confusions.tsv` contabiliza substituições no alinhamento, do OCR para a referência.
  Em 35 pares com 40 ou mais letras e fit de pelo menos 0,80 a substituição mais frequente
  ocorreu seis vezes. Não há confirmação manual para atribuir o erro a um dos lados.
  Por isso não foi aplicada uma tabela de correções N6.

### Direção

Nos 5.510 pares siríacos com ao menos 20 letras, a inversão completa melhorou o fit em mais
de 0,10 em um caso e piorou em 1.213. Inverter palavras por linha melhorou sete e piorou 948.
Nos 657 pares árabes com o mesmo corte de extensão, a inversão completa melhorou um e piorou 517.

Entre os 3.814 grupos da política B, as medianas de fit foram 0,347 na ordem original,
0,300 após inversão completa e 0,317 após inversão das palavras por linha.
O Levenshtein global teve mediana de 0,163. O fit com espaços N4 chegou a 0,412.
Espaços frequentes podem aumentar coincidências. Entre os 784 grupos com outro bloco
comparável na página, em 21 o melhor vizinho superou a referência em mais de 0,10.

### Controles de outra obra

Medianas nos mesmos 3.348 grupos da política B com controle elegível.

| Métrica | Bloco indicado | Outra obra |
|---|---:|---:|
| Bigramas | 0,631 | 0,582 |
| Trigramas | 0,218 | 0,163 |
| Smith-Waterman | 0,089 | 0,056 |
| LCS direcional | 0,745 | 0,712 |
| Fit | 0,347 | 0,303 |

O denominador da LCS é o comprimento do recorte. Uma referência longa oferece muitas
oportunidades de encontrar a mesma subsequência com grandes lacunas. Para decidir
uma substituição, a interpretação depende de extensão, escrita, posição e revisão visual.

## Reconhecimento local

A amostra é determinística, em rodízio entre estratos de PSM e decisão, subdividindo
revisões pelas políticas elegíveis. Dentro do estrato a ordenação usa SHA-256 do ID
com prioridade aos dois exemplos PO025-35-1 e PO025-35-2. As proporções da amostra
não estimam a frequência de cada problema na coleção.

O TSV da região de referência usa coordenadas absolutas do PNG. As saídas em
`samples.jsonl` registram tamanho do raster e ROI por variante. A margem é de oito pixels
limitada pela página. As imagens recortadas têm origem local. A ampliação é de duas vezes
e a binarização usa limiar 160 na escala de cinza de oito bits. A comparação dessas duas
variantes usa o recorte simples como controle. O PSM 13 e a troca de 7 para 6 são avaliados
somente para linhas isoladas. Forçar um bloco multilinha em uma única linha perderia conteúdo.

`model-comparison.tsv` usa MeanTextConf do Tesseract, não a média de palavras do cache.
O relatório `reconstruction.tsv` compara letras com o texto nativo. A reconstrução
passa pelo distribuidor de palavras que alimenta o XML e só entra na comparação
quando todas as linhas e palavras são recuperadas. O replay reutiliza o TSV salvo e
identifica linhas divididas pela coluna usando a caixa física além do ID. A comparação
termina antes da serialização editorial do XML.

### Resultados dos 200 recortes

Foram avaliados 102 blocos e 98 linhas. O texto nativo, o iterador e o TSV concordaram
nas sequências de letras dos 200 recortes. Oito sequências mudaram ao ordenar por X
decrescente. O primeiro ensaio encontrou oito ambiguidades por ID em colunas distintas.
O replay com a caixa física corrigiu as oito. O resultado definitivo está em
`.work/benchmark-rtl-syr-replay/reconstruction.tsv`. Em 194 reconstruções completas
as letras permaneceram idênticas às nativas. Seis ficaram incompletas.

| Variante | N | Diferença média de confiança | Diferença média de trigramas em pp |
|---|---:|---:|---:|
| syr+migne | 200 | +4,42 | −4,15 |
| migne+syr | 200 | +3,06 | −5,16 |
| Margem de 8 px | 200 | +0,47 | +0,91 |
| Recorte simples | 200 | −0,17 | +0,01 |
| Binarização sobre recorte | 200 | +0,75 | +0,32 |
| Ampliação sobre recorte | 200 | −3,55 | −1,81 |
| PSM 13 em vez de 7 | 98 | +2,76 | +0,86 |
| PSM 6 em vez de 7 | 98 | −0,65 | −1,29 |

O cache anterior diferiu da nova leitura em 46 sequências de letras. O digest do
modelo syr registrado nos 200 recortes amostrados coincide com o do arquivo instalado.
Na PO017-270-3, repetir isoladamente a região e repetir a página com o reclassificador
também produziu divergência frente ao cache. A causa ficou em aberto. As diferenças
da tabela usam o controle executado na mesma rodada.

Na PO025-035 os dois grupos investigados reproduziram as letras do cache em todas
as representações. O primeiro retângulo inclui o cabeçalho francês e quatro linhas
siríacas. O segundo grupo começa abaixo dele. Os escores fit foram 0,278 e 0,286.
O controle de outra obra teve 0,294 e 0,261. Não há base para promover essas
transcrições a texto verificado automaticamente.
