# Quantos tokens entram em uma chamada por obra?

Estudo local de 25/12/2026 · [Delimitação do índice](kg_delimitacao_indices.md) · [Piloto PL010](kg_piloto_pl010.md)

**Para planejar uma chamada por intervalo de páginas, use o tamanho integral.**
Para estimar o tamanho do acervo sem repetir páginas, use o rateio. Em 128k,
123 entradas passam no segundo cálculo e excedem o orçamento no primeiro.
O recorte por blocos pode reduzir novamente o tamanho.

## Base e interpretação

Conferi as 4.788 chaves e seus volumes no SQLite local e recalculei os agregados
dos CSV do projeto vizinho `cppsemanticchunker`. Das 288.278 páginas inventariadas
em 407 volumes, 69.161 foram tokenizadas no levantamento original. Nesta revisão
a recontagem direta ficou restrita ao piloto. As unidades estatísticas são entradas
bibliográficas, que podem incluir coletâneas, subdivisões ou títulos duplicados.

| Coleção | Entradas com tokens | Mediana rateada | Média rateada | Soma rateada | Soma dos intervalos integrais |
|---|---:|---:|---:|---:|---:|
| PG | 1.946 | 30.673 | 132.854 | 258.533.138 | 310.588.992 |
| PL | 2.648 | 23.306 | 88.027 | 233.094.433 | 266.714.943 |
| PO | 116 | 123.973 | 134.292 | 15.577.854 | 16.138.454 |
| Total | 4.710 | 27.434,5 | 107.687 | 507.205.425 | 593.442.389 |

A diferença de **86.236.964 tokens** estima a repetição ao enviar cada intervalo
completo uma vez. Há ainda 41.294.982 tokens fora dos intervalos. Somados ao
rateio, chegam a 548.500.407 tokens de texto limpo no inventário. O total integral
pode exceder o acervo porque uma página pode aparecer em várias chamadas.

## Como foi feita a estimativa

1. `tools/work_tokens.py` resolve os nomes físicos de `works` e agrupa páginas com
   o mesmo conjunto de entradas. Ver [regras e falhas](kg_delimitacao_indices.md).
2. `tools/volume_tokens.py` ordena cada grupo por tamanho do arquivo e nome, cria
   até oito estratos e sorteia até duas páginas por estrato, ou quatro para PO
   e grupos com mais de 160 páginas. A semente depende do volume e início do grupo.
   Com JSONL completo, usa todas as páginas. A estimativa pondera cada média
   pelo tamanho do estrato.
3. O adaptador legado `parse_blocks` e `prepare_model_ocr` fornece o texto.
   Para contar, aplica-se NFC, compactam-se os espaços e separam-se blocos por
   duas quebras de linha. Excluem-se notas marcadas, cabeçalhos, rodapés, ruído,
   marginalia e a marca isolada de digitalização do Google. O perfil
   `principal_o200k` restringe ainda os tipos de bloco. Essa classificação
   automática pode perder títulos ou incluir material de outra autoria.
4. O método soma contagens por página com `o200k_base` e distribui cada grupo entre
   as entradas por divisão inteira com resto. `limpo_o200k` é a parcela atribuída.
   O intervalo integral vale `exclusivo_o200k + disputado_o200k`. O erro padrão
   do CSV se refere à parcela rateada e mede amostragem. Fronteiras equivocadas,
   omissões do OCR e diferenças de tokenizador exigem verificações próprias.

## Simulação de contexto

Para janela W, reservar 4.096 tokens de instruções, saída S = min(W/4, 32.768)
e 5% sobre o texto para marcação. O teto de texto é ⌊(W − 4.096 − S) / 1,05⌋.
Aqui 1k equivale a 1.024 tokens. A cobertura de tokens é a fração da soma rateada
nas entradas que passam pelo critério rateado.

| Janela | Teto de texto | Entradas pelo rateio | % das 4.710 | % dos tokens rateados | Entradas pelo intervalo integral |
|---|---:|---:|---:|---:|---:|
| 32k | 19.504 | 2.037 | 43,2 | 2,78 | 1.880 |
| 64k | 42.910 | 2.814 | 59,7 | 7,32 | 2.636 |
| 128k | 89.721 | 3.437 | 73,0 | 15,15 | 3.314 |
| 256k | 214.552 | 4.062 | 86,2 | 32,64 | 3.967 |
| 512k | 464.213 | 4.446 | 94,4 | 56,47 | 4.361 |
| 1.024k | 963.535 | 4.638 | 98,5 | 81,34 | 4.608 |

Uma entrada que cabe pode produzir mais itens do que a saída aceita. Para decidir
sobre um envio, medir o texto delimitado e o pedido efetivamente serializado
com o tokenizador do modelo, incluindo instruções, esquema e identificadores.
Registrar separadamente teto de saída, motivo de término e uso informado pelo
provedor. Uma extração curta e válida também pode omitir argumentos.

## Reprodução dos agregados

Executar na raiz do pdfocr. Os CSV ficam no diretório de build externo, que
pode mudar. Os SHA-256 desta revisão são

- `tokens-obras.csv` — `30838ec33b0826e8bc58fa9c98db695ce0a57de2be6b67d62ab02a71792514ab`
- `cobertura-obras.csv` — `862a3ddd56b3852a05f55e8781553a8b53a090ad84e70092ba7032f2ee5c8da9`

```bash
python3.11 - <<'PY'
from pathlib import Path
import csv
from statistics import mean, median

base = Path("/mnt/projects/Projects/cppsemanticchunker/build")
with (base / "tokens-obras.csv").open(encoding="utf-8-sig") as f:
    rows = list(csv.DictReader(f, delimiter=";"))
for collection in ("PG", "PL", "PO", ""):
    selected = [r for r in rows if r["volume"].startswith(collection)
                and int(r["limpo_o200k"] or 0) > 0]
    share = [int(r["limpo_o200k"]) for r in selected]
    full = [int(r["exclusivo_o200k"]) + int(r["disputado_o200k"]) for r in selected]
    print(collection or "Total", len(share), median(share), mean(share), sum(share), sum(full))
for k in (32, 64, 128, 256, 512, 1024):
    w = k * 1024
    cap = (w - 4096 - min(w // 4, 32768)) * 100 // 105
    fits = [t for t in share if t <= cap]
    print(k, cap, len(fits), 100 * len(fits) / len(share),
          100 * sum(fits) / sum(share), sum(t <= cap for t in full))
PY
```
