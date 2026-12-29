# Fronteiras v2 e planejamento por seção

A CLI analisa um volume por vez. Os bancos são abertos em leitura. O cálculo usa o
mesmo módulo nativo `tiktokencxx` do [inventário](kg_volume_cpp.md). Nenhuma etapa faz inferência.
O relatório inclui manifestos, portanto convém gravá-lo fora do repositório.

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-boundaries-v2.cpp --volume PL010 --run 22 --dry-run \
    --context 32000 --max-tokens 8192 --overhead 4096 > "$dir/plano.json"
jq .totals "$dir/plano.json"
jq -r '.works[] | [.work_key, .start.page, .start.block_id,
    .index_link.page, .start.summary_match, (.alphabetical_mentions | length),
    (.plan.sections | length), (.plan.calls | length), .status] | @tsv' "$dir/plano.json"
```

O argumento `--run` indica a execução dos resumos v2. O padrão 0 usa a seleção
de [kg-boundaries](kg_boundaries_cpp.md). É possível substituir as fontes com
`--corpus`, `--index`, `--summaries`, `--history` e `--alphabetical`.

## Preparar um recorte para o playground

O exemplo seleciona a segunda chamada planejada para os fragmentos. Os índices
de `calls` começam em zero. Use o relatório de 32 mil tokens acima. Na janela
de 128 mil, os fragmentos cabem juntos em uma chamada.

```bash
jq -e --arg key PL010_fragmenta_historica --argjson i 1 '
    .works[] | select(.work_key==$key and .status=="candidate")
    | .plan.calls[$i] as $c | select($c.fits==true)
    | .manifest | .spans=.spans[$c.span_begin:$c.span_end]
' "$dir/plano.json" > "$dir/recorte.json" &&
./tools/ocr/cli/kg-work.cpp "$dir/recorte.json" --model gpt-5.4 \
    --max-tokens 8192 --dry-run > "$dir/pedido.json"
```

Cada chamada usa apenas os trechos selecionados. Para estudar o efeito do
contexto global, extraia o manifesto inteiro da obra e use `kg-work.cpp --section s2`
se houver espaço para a entrada integral. O modo `--isolated` restringe também a leitura.

## Critérios e limitações

- A v2 conserva os inícios da v1 quando há manifesto. Nos demais casos, procura
  títulos em maiúsculas nas 11 primeiras páginas do intervalo, no destino do
  índice e nas páginas sugeridas pelos resumos verificados. Aceita títulos em
  cabeçalhos e rodapés. Títulos correntes numerados, empates e falsos positivos
  merecem revisão. A ordem e os offsets pertencem à representação preparada do OCR.
- `index_link` compara o título com entradas do índice bibliográfico cujo arquivo
  de destino cai dentro do intervalo. Usa cobertura de palavras nos dois sentidos
  com mínimo de 60%. A comparação ignora a ordem, normaliza ligaduras e permite
  uma edição em palavras latinas ASCII com pelo menos cinco letras. A busca no
  OCR aceita cobertura de 74%, com uma regra separada para coleções de fragmentos.
  A pontuação acrescenta bônus de localização e formato. Não é probabilidade.
- `alphabetical_mentions` registra até três associações textuais por obra.
  Os termos e a posição na sequência normalizada permitem verificar o vínculo
  em `alphabetical_entries.entry_raw`. São indícios lexicais. Uma menção temática
  pode coincidir com um título. Esses vínculos não determinam os cortes.
- `start.summary_match` exige `work_start` ou `title_page` da obra na página de
  abertura, com OCR verificado. Os sinais dos resumos também participam da
  seleção, portanto a concordância não mede acurácia independente.
- `first` e `last` são os limites do índice. O recorte pode parar antes de outra
  obra ou rubrica editorial ou avançar uma página com continuação indicada por
  resumo verificado da mesma execução. Confira `possible_continuation`,
  `continuation_until`, `editorial_stop` e os últimos trechos do manifesto.
  Um bloco misto pode conter notas ou material de outra voz.
- A v2 procura sequências de livros, fragmentos e dissertações com numerais
  romanos até XX ou uma lista de ordinais latinos. Não infere números ausentes.
  Só acompanha uma sequência por obra. A primeira seção dos livros e fragmentos
  inclui o título geral. As dissertações começam depois do texto inicial.
  Se a v1 já identificou seções internas, o manifesto original pode ser preservado.
- Os objetos JSON de cada bloco, com identificadores, seção e separador, são
  tokenizados separadamente em `o200k_base`. A capacidade disponível é
  `context - max_tokens - overhead`. O agrupamento junta seções consecutivas
  inteiras enquanto couberem. Se uma seção excede o limite, usa fronteiras entre
  trechos. Um trecho individual grande demais bloqueia a obra. Os intervalos
  de chamada são contíguos e o limite final é exclusivo.
- `draft_manifest` separa rascunhos bloqueados. `manifest` é sempre candidato
  sujeito a revisão. A cobertura das chamadas vale para o recorte selecionado.
  O método ainda pode omitir passagens, incluir aparato editorial ou perder
  contexto entre chamadas. O limite de saída precisa de avaliação com o modelo.

## Avaliação local do PL010, resumos 22

A v1 obteve três manifestos. A v2 localizou 15 inícios e produziu 13 manifestos
candidatos. *De Trinitate* ficou em revisão por divergência do OCR nas páginas
58 e 87 e a *Præfatio* de Nicolau Fabro pela página 457.

| Sinal | Obras | Exemplo de conferência |
|---|---:|---|
| Ligação a uma entrada bibliográfica | 14 | *De Synodis* começa em 244/b5, após os preliminares iniciados em 240 |
| Menção no índice alfabético | 9 | Há tanto títulos quanto passagens temáticas sobre a unidade do Pai e do Filho |
| Abertura indicada pelos resumos | 14 | Em 448/b5 o título de *De Essentia* aparece sem sinal de abertura do resumo |
| Obras iniciadas na mesma página | 2 | Em 448/b13 começa o prefácio de Nicolau Fabro |

O destino bibliográfico pode indicar a introdução. Em *Contra Arianos* aponta
para 307, enquanto a abertura do texto está em 309/b6. O manifesto coincide
com o piloto anterior, incluindo a mudança de voz dentro de 313/b4.
Em *Contra Constantium*, a abertura em 293/b6 precede o cabeçalho corrente da
297. O recorte alcança a página 306, além do limite bibliográfico 305.

| Obra | Seções | Tokens dos blocos JSON | Chamadas em 32.000 | Chamadas em 128.000 | Chamadas em 1.000.000 |
|---|---:|---:|---:|---:|---:|
| De Trinitate, rascunho bloqueado | 12 | 283.582 | 21 | 4 | 1 |
| Ad Constantium | 2 | 8.268 | 1 | 1 | 1 |
| Fragmenta historica | 15 | 65.680 | 5 | 1 | 1 |
| Epistola seu Libellus e dissertações | 4 | 148.921 | 10 | 3 | 1 |

Os livros de *De Trinitate* começam nas páginas 17, 29, 42, 52, 69, 83,
103, 121, 143, 176, 203 e 221. Os fragmentos começam em 318, 320, 333,
343, 345, 347, 352, 354, 356, 357, 359, 361, 363, 363 e 364.
Os cinco grupos da janela menor foram I, II, III–IV, V–X e XI–XV.

Com 4.096 tokens de reserva fixa e saídas de 8.192 e 32.768, respectivamente,
as 13 obras candidatas geraram 28 e 15 pedidos locais. Todos foram preparados
com `kg-work.cpp --dry-run`. Somando os conteúdos de sistema e usuário,
os máximos observados foram 20.424 e 91.302 tokens. Essas medidas excluem
o envelope do provedor e o esquema externo de resposta. Não houve inferência.
Os planos cobriram os trechos escolhidos sem lacunas ou sobreposições, e nenhum
intervalo de bytes foi utilizado por duas obras. A completude histórica ainda
precisa de revisão.

A regressão `./tools/ocr/tests/kg-boundaries-v2.cpp` usa um banco temporário e
testa isolamento entre volumes, variantes latinas, título corrente, rodapé,
corte UTF-8, página compartilhada, orçamento e bloqueio de trecho excessivo.
