# Inventário de obras por volume

O `kg-volume.cpp` percorre as entradas bibliográficas de um volume e prepara
manifestos candidatos para revisão. Só existe o modo local. O comando abre os
três bancos em leitura, preserva o OCR e não envia pedidos ao modelo.

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-volume.cpp --volume PL010 --run 22 --dry-run \
    --context 128000 --max-tokens 32768 --overhead 4096 > "$dir/volume.json"
jq '.totals' "$dir/volume.json"
jq -r '.works[] | [.work_key,.status,.interval_tokens,.candidate_tokens,
    .fits_estimate,(.blockers|join(","))] | @tsv' "$dir/volume.json"
```

`--run` seleciona a execução dos resumos v2. O padrão 0 usa a seleção de
[kg-boundaries](kg_boundaries_cpp.md) por página, com preferência pelos resumos
atuais. A seleção de mais de uma execução na mesma obra bloqueia o manifesto.
`--index`, `--summaries`, `--history` e `--corpus` permitem substituir as fontes.

Para conferir um candidato com o [playground por obra](kg_work_cpp.md),
ainda sem chamada externa, extraia o manifesto do relatório.

```bash
jq -e '.works[] | select(.work_key=="PL010_contra_arianos_auxentium"
    and .status=="candidate") | .manifest' "$dir/volume.json" > "$dir/piloto.json"
./tools/ocr/cli/kg-work.cpp "$dir/piloto.json" --model gpt-5.4 --dry-run > "$dir/pedido.json"
```

## Interpretação

- `blocked` indica pendência de delimitação. `candidate` indica manifesto com
  hashes e offsets UTF-8 validados. Todos exigem revisão. Confira principalmente
  as páginas compartilhadas e os finais inferidos pelo próximo início ou fim do volume.
- `interval_tokens` soma as páginas físicas, incluindo notas e cabeçalhos.
  Cada página compartilhada entra integralmente nas obras correspondentes.
  Somar essas linhas duplica texto. `indexed_pages` conta as páginas físicas
  distintas encontradas nos intervalos.
- `candidate_tokens` mede o recorte do manifesto. Em ambas as medidas os textos
  preparados são unidos com duas quebras de linha, por página no intervalo
  e por obra no candidato. O estudo de [tokens por obra](kg_tokens_por_obra.md)
  emprega outros filtros e rateio.
- `estimated_total` usa o candidato quando disponível, senão o intervalo completo,
  com acréscimo de 5% arredondado para cima, `--overhead` e `--max-tokens`.
  `fits_estimate` compara essa soma com `--context`. O cálculo é aproximado.
  Uma resposta extensa pode truncar mesmo quando a entrada cabe. Se faltam
  páginas ou falha a leitura, consulte `measured_pages` e `measured_tokens`.
  Uma contagem parcial deixa o total do intervalo e a previsão de encaixe nulos.
- A contagem usa o módulo C++ `tiktokencxx` e carrega `o200k_base` uma vez por
  processo. `encode_ordinary` trata marcadores especiais do OCR como texto.
  O inventário une os blocos com duas quebras de linha antes de contar cada
  página ou candidato. Os planejadores que pedem contagens por trecho recebem
  uma contagem independente por entrada, na ordem original.
- O SDK local fornece o módulo, a biblioteca estática e os vocabulários em
  `~/.local/sdk/share/tiktokencxx/encodings`. O carregador também aceita
  o cache local indicado por `TIKTOKEN_CACHE_DIR`. A execução é offline.
  Confira a descoberta com `pkg-config --static --cflags --libs tiktokencxx`
  e `cxx_execute packages resolve tiktokencxx`. Os scripts incluem
  `--package=libpcre2-8` para ligar a dependência privada da biblioteca estática.
- O leitor compartilhado do KG tenta XML estrito primeiro. Para um `&` literal
  inválido, compara os blocos do HTML em UTF-8 com os do XML escapado em memória.
  Só aceita igualdade completa, incluindo tipos, IDs, textos, offsets e hashes.
  `html_verified_pages` registra os casos. O resumo continua sendo comparado
  com os bytes originais. Estruturas quebradas permanecem bloqueadas.

## PL010 com a execução de resumos 22

Das 15 entradas, 3 geraram manifesto e couberam na simulação de 128.000 tokens.
Das 447 páginas distintas em intervalos, 277 e 448 são compartilhadas.

| Candidato | Intervalo físico | Tokens do intervalo | Tokens do candidato |
|---|---|---:|---:|
| PL010_censura_hymni | 281 | 1.355 | 710 |
| PL010_contra_arianos_auxentium | 307–313 | 13.379 | 5.518 |
| PL010_sermo_dedicatione_ecclesiae | 444–445 | 3.970 | 2.213 |

Onze entradas ficaram sem título único confirmado. O histórico de OCR divergiu
nas páginas 58, 87 e 457, atingindo duas entradas, uma delas também sem título
único. A leitura HTML conferida recuperou as páginas 143 e 324. Com isso,
os intervalos de *De Trinitate* e *Fragmenta historica* puderam ser medidos
em 465.393 e 107.962 tokens, respectivamente.
