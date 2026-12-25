# text2imagepatristica — treinamento sintético com variações por página

**Estado da proposta** — desenho arquitetural para C++23. O [gerador de ruído](../../noise/README.md)
já processa imagens e recortes. A integração com o renderizador do Tesseract, a
gravação multipágina e a configuração a seguir ainda precisam ser implementadas.

## Decisão central

Manter **um chunk de texto por LSTMF**. A cada página, escolher a tipografia,
calcular quanto texto cabe e aplicar um perfil de degradação. A próxima página
começa no primeiro byte ainda não consumido. Assim, podemos variar a aparência
sem multiplicar os arquivos nem distribuir versões do mesmo trecho entre treino
e avaliação.

O fluxo sintético parte de texto conhecido. O [sample.py](../../sample.py) continua
responsável pelos recortes reais. Os dois fluxos podem compartilhar a inspeção
dos LSTMF e a preparação das listas. O [exportador de amostras reais](../training/EXPORT_TRAINING_BUNDLES.md)
documenta a validação e a publicação de lotes que podemos reaproveitar.

## Como funciona hoje

Os caminhos de `tesstrain/` abaixo pressupõem os dois repositórios lado a lado.

| Componente existente | Comportamento observado |
|---|---|
| `tesstrain/make_train_v2.sh` e `chunk_manager.py` | Dividem o texto em chunks com alvo de 5.000 linhas e selecionam parâmetros de renderização. |
| `tesstrain/src/tesstrain/generate.py` | Chama `text2image` por fonte e exposição. Usa o mesmo nome de saída quando a combinação se repete. |
| `tesstrain/tesseract/src/training/text2image.cpp` | Renderiza páginas, aplica degradação, binariza no limiar 128 e grava TIFF G4 e BOX. |
| `tesstrain/tesseract/src/training/pango/stringrenderer.cpp` | Calcula a quebra de página, renderiza com Pango/Cairo, acumula caixas e retorna os bytes UTF-8 consumidos. Trocar a fonte preserva as caixas anteriores. |
| `tesstrain/tesseract/src/ccmain/linerec.cpp` | Agrupa caixas por linha, procura blocos de texto sobrepostos, recorta a imagem e embaralha as amostras no documento LSTMF. |

Na execução histórica inspecionada, 4.344.300 linhas formaram 869 chunks.
As listas do Migne512 tinham 782 chunks de treino e 87 de avaliação, sem IDs
compartilhados. Esses números descrevem aquela execução. O número de linhas
de entrada pode diferir da quantidade de amostras recuperadas.

## Fluxo proposto

```text
training_text → divisão e partição por conteúdo → chunk_000001/text.txt
                                                      │
                             text2imagepatristica     │
                             ┌────────────────────────┘
                             ▼
                  selecionar estilo da página
                             ↓
               StringRenderer → imagem limpa + caixas
                             ↓                    │
               pdfocr.ocr.noise                   │
                             ↓                    ↓
                   TIFF multipágina              BOX
                             └─────────┬──────────┘
                                       ↓
                             tesseract lstm.train
                                       ↓
                              inspeção e publicação
                                       ↓
                         chunk_000001.lstmf + manifesto
```

O shell conserva divisão, paralelismo, retomada e listas. O executável C++23
escolhe os estilos e entrega um par TIFF/BOX por chunk. O orquestrador chama
o Tesseract e valida o resultado. No modo patrístico, substituir o laço externo
de fontes e exposições por uma chamada por chunk. Apenas trocar o binário em
`generate_font_image()` ainda repetiria o texto. Manter o fluxo convencional
disponível para comparação.

### Paginação e alinhamento

1. Abrir uma instância de `StringRenderer` por chunk, com dimensões e DPI
   constantes. Usar uma semente derivada da semente global, do hash do texto,
   do índice da página e da etapa. A ordem dos processos não deve mudar a saída.
2. Antes do layout, configurar família, estilo, corpo, espaçamento e entrelinha.
   Escolher fontes com cobertura dos caracteres do trecho. Registrar palavras
   removidas ou caracteres ausentes. Se houver perda não autorizada, interromper
   a publicação e indicar o trecho para revisão.
3. Renderizar o texto restante e avançar pelo número de **bytes** retornado.
   Falhar se houver texto restante sem progresso, página ausente ou limite de
   páginas atingido antes do fim. Registrar o intervalo semiaberto de bytes
   de cada página no texto normalizado em NFC.
4. Converter a página limpa em cobertura de tinta e aplicar
   [pdfocr.ocr.noise](../../tools/ocr/modules/pdfocr.ocr.noise.cppm) antes da
   binarização. Começar com efeitos fotométricos. Desligar a degradação e a
   rotação originais nesse modo para evitar aplicar efeitos em duplicidade.
5. Gravar a página imediatamente em TIFF de 8 bits em tons de cinza com
   compressão sem perdas. Manter RGB opcional para inspeção. Conferir que o
   índice de página do BOX começa em zero e coincide com a ordem no TIFF.
6. Ao terminar, chamar `WriteAllBoxes()` uma vez. Preservar espaços, clusters,
   diacríticos e o tab literal que encerra a linha. Manter TIFF e BOX com a
   mesma base de nome durante a conversão. Uma página pode gerar muitas amostras.

Rotações, curvatura e perspectiva ficam para uma etapa posterior. Qualquer
mudança geométrica deve transformar também as caixas no referencial da imagem
gravada. O BOX usa origem inferior esquerda e o OpenCV usa superior esquerda.

### Distribuição das variações

| Unidade | O que varia |
|---|---|
| Chunk | Identidade do texto, partição, semente e política de amostragem |
| Página | Fonte, corpo, entrelinha, perfil, iluminação geral e pressão média |
| Região | Granulação, contraste local, desgaste, fragmentação e densidade da tinta |

Exemplo de configuração **proposta**, com pesos experimentais. Os perfis
`PO002`, `PO009` e `PO023` já existem. O controle limpo e os perfis específicos
de PL e PG precisam de implementação no novo executável.

```toml
[generator]
seed = 42
resolution = 300
page_width = 3600
page_height = 4800
passes = 1

[typography]
point_sizes = [9, 10, 11, 11, 11, 12, 12, 13]
leading = [4, 5, 6, 6, 7, 8, 10, 12]

[fonts]
"GFS Didot" = 30
"Old Standard TT" = 30
"New Athena Unicode" = 30
"GFS Didot Italic" = 10

[profiles]
clean = 10
migne_pl = 30
migne_pg = 35
PO002 = 10
PO009 = 10
PO023 = 5
```

Medir a distribuição por **linhas efetivamente gravadas**. Uma página com
corpo pequeno comporta mais linhas. Se necessário, ajustar os sorteios seguintes
para compensar a diferença. A primeira versão percorre o texto uma vez.
Uma extensão futura poderá repetir trechos com glifos raros sob outras
condições, sempre mantendo a partição do texto de origem.

## Identidade, partição e retomada

```text
synthetic/
├── config.toml
├── manifest.jsonl
├── train/
│   ├── chunk_000001.lstmf
│   └── chunk_000001.json
├── eval/
│   ├── chunk_000002.lstmf
│   └── chunk_000002.json
├── list.train
└── list.eval
```

- Fixar a partição antes da renderização. Para comparar com o Migne512,
  reutilizar as listas anteriores após conferir o conteúdo de cada chunk.
  Em um corpus novo, uma opção determinística é usar os primeiros 64 bits do
  SHA-256 do texto NFC com quebras LF, em ordem big-endian, módulo 1.000.
  Valores abaixo de 900 vão para treino e os demais para avaliação.
- Guardar o hash completo e o ID legível. Ao mudar o chunking, auditar
  sobreposição de linhas normalizadas entre partições. Hashes de chunks
  diferentes podem conter citações idênticas. Reservar obras inteiras quando
  o objetivo for medir generalização para novos textos.
- Registrar por chunk o hash do texto e da configuração, versões dos binários,
  arquivos de fonte, partição, contagens e checksum do LSTMF. Por página,
  registrar intervalo de bytes, fonte, corpo, entrelinha, perfil, parâmetros
  efetivos, sementes e eventuais perdas.
- Gerar em área temporária e publicar somente após validação. Retomar apenas
  quando manifesto, entradas e checksum conferirem. Montar as listas a partir
  dos manifestos válidos. Guardar TIFF e BOX sob demanda para diagnóstico.

## Prova de conceito e critérios de aceitação

1. **Integração.** Testar Clang 23 e `cxx_execute` com `libpango_training.a`
   e dependências da árvore local do Tesseract. Isolar headers internos em
   `pdfocr.ocr.renderer`. Confirmar a origem do pacote Python e os caminhos de
   cada binário. Na inspeção, a venv de `tesstrain` importava `../faria` e o log
   histórico usava `/usr/bin/text2image` e `/usr/bin/tesseract`.
2. **Controle limpo.** Renderizar um trecho latino e grego politônico com pelo
   menos duas páginas, mudando fonte e entrelinha. Conferir continuidade dos
   bytes, dimensões, caixas, diacríticos e ausência de cortes ou duplicações.
3. **Conversão.** Comparar as transcrições do BOX com as recuperadas por
   [lstmf_info](../../tools/lstmf_info.cpp) como multiconjuntos, preservando
   repetições. Conferir separadamente diferenças entre texto de origem e BOX.
   No `chunk_0000` histórico, 5.000 entradas produziram 5.000 amostras, mas
   quatro transcrições divergiram após normalizar NFC e espaços. Entre os
   símbolos ausentes estavam ℣, ℟ e ∅.
4. **Ruído.** Comparar o mesmo conteúdo limpo, com degradação convencional e
   com degradação patrística. Inspecionar recortes e medir tempo, memória,
   tamanho do LSTMF e distribuição de amostras por perfil.
5. **Treino.** Comparar modelos com o mesmo orçamento de treino e partições
   fixas. Medir CER em fac-símiles reais reservados por coleção e escrita,
   incluindo erros de diacríticos gregos.

Se a linkagem com as APIs internas se mostrar inviável, avaliar primeiro um
pós-processador do TIFF original com as degradações desativadas. Esse caminho
preserva os boxes, mas recebe uma imagem já binarizada e perde a cobertura
parcial dos traços. A comparação deve medir o efeito dessa perda no treino.
