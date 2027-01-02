# PL010 — replay das âncoras do DeepSeek

A execução de `deepseek-v4.1-flash:cloud` terminou com `stop`, 14.233 tokens
de entrada e 54.156 de saída. Os 139 alvos do [POC C](kg_anchors_cpp.md)
receberam respostas. Há 111 textos de âncora distintos, pois uma citação
pode atender a vários alvos.

| Alvos | Literais | Após recuperar espaços | Sobrepostos ao suporte anterior |
|---|---:|---:|---:|
| Formas | 39/40 | 40/40 | 29/40 |
| Termos de questões | 81/81 | 81/81 | 81/81 |
| Origem de relação | 9/9 | 9/9 | 8/9 |
| Destino de relação | 9/9 | 9/9 | 9/9 |
| Total | 138/139 | 139/139 | 127/139 |

T36 troca a quebra de linha e a indentação após `in` por um espaço.
A passagem original ocupa [1255, 1295) em bytes UTF-8 de PL010:p311:b6
e se sobrepõe a E51 e EE02. A busca literal encontrou as cinco formas
sem suporte no controle anterior, T9, T17, T18, T33 e T37. Elas fazem parte
dos 12 casos fora das citações anteriores. A sobreposição mede localização.
A interpretação permanece sem avaliação.

## Reproduzir sem rede

```bash
dir=$(mktemp -d)
./tools/ocr/tests/kg-anchor-replay.cpp arquivo.json arquivo-anchors.json > "$dir/report.json"
jq '{strict:.strict.located, recovered:.reconciled.located, fallback, review:.reconciled.review}' "$dir/report.json"
jq '.answer' "$dir/report.json" > "$dir/candidate.json"
./tools/ocr/cli/kg-anchors.cpp arquivo.json --validate "$dir/candidate.json"
```

O [replay](../../tools/ocr/tests/kg-anchor-replay.cpp) exige registros
correspondentes e preserva a resposta original. Sem argumentos, executa
as regressões sintéticas. O [módulo](../../tools/ocr/modules/pdfocr.ocr.kg_anchor_review.cppm)
tenta recuperar somente citações ausentes, dentro do recorte declarado.
Uma ocorrência única com diferenças apenas no tamanho ou tipo de sequências
de espaço, tabulação, CR e LF permite restaurar a citação do OCR. Depois,
o validador original reavalia a cópia. Os offsets em `fallback` são locais
ao recorte e os de `reconciled.matches` incluem a base do bloco.

O buscador compartilhado usa Levenshtein semiglobal sobre grafemas
normalizados para sugerir candidatos quando falham as buscas anteriores.
Exige ao menos 24 grafemas e limita a distância a 5% arredondados para
baixo, até oito edições. Essas sugestões e ocorrências ambíguas ficam
pendentes. A regressão cobre um erro de uma letra. Este lote real não
precisou de nenhuma edição de letras, portanto ainda não calibra esse limite.
