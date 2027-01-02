# Censo de tokens do OCR

[kg-token-census.cpp](../../tools/ocr/cli/kg-token-census.cpp) lê os arquivos
locais do OCR e mede o texto preparado pelo adaptador do KG em C++23.
Usa [tiktokencxx com o200k_base](kg_volume_cpp.md). O processo é offline.
Os bancos de fontes e os originais do OCR são abertos para leitura.

## Executar

Na raiz do projeto, prepare um diretório local e um banco exclusivo. Para
aproveitar as fronteiras v2 do PL010, gere o relatório uma vez.

```bash
dir=.work/kg-token-census
mkdir -p "$dir/boundaries"
./tools/ocr/cli/kg-boundaries-v2.cpp --volume PL010 --run 22 --dry-run > "$dir/boundaries/PL010.json"
./tools/ocr/cli/kg-token-census.cpp --volume PL010 --db "$dir/tokens.db" \
    --boundaries "$dir/boundaries" > "$dir/PL010.json"
jq '.totals' "$dir/PL010.json"
```

Para o censo integral, selecione explicitamente `--all`. O processo percorre
os volumes PG, PL e PO em ordem, um por vez, inclusive sufixos como PG007.01
e PL115-1. O andamento sai em stderr. O JSON final sai em stdout.

```bash
./tools/ocr/cli/kg-token-census.cpp --all --db "$dir/tokens.db" \
    --boundaries "$dir/boundaries" > "$dir/corpus.json"
jq '{totals,by_collection,without_text_directory}' "$dir/corpus.json"
```

- `--corpus` usa `teste` por padrão. Cada arquivo regular com extensão `.txt`
  em `VOLUME/text` conta uma vez. Diretórios sem `text` são listados no modo integral.
- `--index` usa `data/patristic_indices.db`. `--no-index` omite a análise
  bibliográfica e remove as medições de obras para os volumes atualizados.
- `--boundaries` é opcional. Aceita um diretório com arquivos `VOLUME.json`
  ou, em modo de volume único, o próprio arquivo. Só manifestos candidatos
  sem bloqueios são usados. Onde não houver candidato, vale o índice de páginas.
  Mantenha as mesmas opções ao retomar para conservar a base da comparação.
- Repetir o comando lê os arquivos e verifica SHA-256. Páginas inalteradas
  reutilizam as contagens, inclusive as entradas inválidas. Os manifestos
  candidatos são revalidados e medidos novamente. O perfil em `census_meta`
  vincula o banco ao caminho canônico do corpus, à revisão do adaptador,
  à versão registrada da biblioteca e ao digest do vocabulário original.
  Ao mudar essas definições, atualize o perfil no código e use um banco novo.
- A transação é por volume. Uma falha de leitura ou um manifesto incompatível
  cancela o volume em curso e encerra com código 2. Volumes anteriores ficam
  gravados. Um XML inválido fica registrado com tokens nulos e diagnóstico.
  Arquivos removidos são descartados ao revisitar seu volume. O JSON abrange
  apenas o conjunto solicitado. O SQLite conserva também volumes não revisitados.

## Como ler as contagens

Use `totals.page_tokens` para o total físico dos arquivos com OCR válido.
Cada página une seus blocos com duas quebras de linha. `page_stats` inclui as
páginas vazias válidas com zero e exclui as inválidas. Os percentis usam o posto
mais próximo por teto. `block_tokens` soma as contagens independentes dos blocos.
O tokenizador pode incorporar separadores em tokens vizinhos, portanto os dois
totais podem divergir.

`by_script` e `by_language` distribuem os tokens de blocos pelos atributos
declarados no OCR. Os rótulos são preservados, inclusive variantes e erros.
`unknown` indica ausência da informação. Um bloco com script latino pode
conter diferentes idiomas.

Em `works_by_basis`, `candidate_spans` mede os trechos UTF-8 do manifesto,
`explicit_pages` mede páginas físicas completas e `next_start` e `volume_end`
indicam finais inferidos. `unlocated` e `incomplete` ficam sem contagem.
Os intervalos bibliográficos podem compartilhar páginas ou omitir material.
Somá-los não reproduz necessariamente o total físico.

## Estimar chamadas

`physical_calls` simula o empacotamento de blocos em ordem física. Reinicia
em cada volume, lacuna interna ou página inválida. Arquivos sem número
identificável ou com numeração repetida entram nas estatísticas por arquivo,
mas são excluídos da sequência física e contabilizados em `ambiguous_files`.
Para preservar fronteiras de obras use `works_by_basis.*.calls`.

Os cenários de 8.000, 10.000 e 12.000 acumulam peças inteiras até o teto.
Uma peça representa o bloco ou o trecho de manifesto conforme a base.
O cenário elástico mantém uma unidade de até 12.000 inteira. Para sequências
maiores, minimiza a soma dos desvios quadráticos em relação a 8.000 por
programação dinâmica. Cada corte interno de seção e cada unidade abaixo de
4.000 adiciona uma penalidade equivalente a um desvio de 4.000 tokens.
São parâmetros experimentais. Peças acima do teto ficam fora das chamadas e
aparecem em `oversized` ou `oversized_blocks`. Precisam de subdivisão posterior.

O orçamento se refere ao alvo de extração. Instruções, schema, contexto lateral
e resposta são custos adicionais. Os cortes elásticos em `detail.simulation.elastic.cuts`
usam índices a partir de zero e fim exclusivo. Para obras candidatas,
`detail.span_tokens` segue a ordem de `detail.spans`. A contagem
`detail.serialized_block_tokens` inclui os identificadores e a formatação de
cada bloco JSON com vírgula, seguindo o planejador de fronteiras v2.

## Conferir no SQLite

```bash
sqlite3 -readonly "$dir/tokens.db" <<'SQL'
SELECT volume, status, count(*), sum(tokens)
FROM census_pages GROUP BY volume, status;
SELECT volume, file, error FROM census_pages WHERE status='invalid' LIMIT 20;
SELECT script, language, sum(tokens) FROM census_blocks GROUP BY script, language;
SELECT work_key, basis, tokens, detail->>'$.simulation.elastic.calls' AS calls
FROM census_works WHERE volume='PL010' ORDER BY tokens DESC;
SQL
```

A regressão `./tools/ocr/tests/kg-token-census.cpp` cria um corpus temporário.
No piloto PL010 foram medidos 524 arquivos, 5.859 blocos e 1.092.167 tokens
por página somados. Os 13 candidatos v2 do run 22 totalizaram 275.614 tokens
de OCR e 295.148 tokens de blocos serializados. As 13 contagens serializadas
coincidiram com os planos v2.
