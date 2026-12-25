# Destinos dos índices recuperados em PG151 e PO009

Campanha: `data/index_catalog/header_opening_targets_20261107_005/`.
Script: `scripts/recover_scoped_body_links.py`.
Plano preservado: `docs/fixtures/index_rebuild/header_opening_targets.json`.

## Resultado de 7 de novembro de 2026

| Volume | Registros examinados | Com candidato de arquivo | Sem candidato | Links |
| --- | ---: | ---: | ---: | ---: |
| PG151 | 277 | 276 | 1 | 734 |
| PO009 | 672 | 659 | 13 | 1.158 |
| Total | 949 | 935 | 14 | 1.892 |

98,5% dos registros desta campanha possuem ao menos um candidato. Isso não
significa que todas as referências de cada registro foram localizadas, nem mede
precisão. Dos números distintos dentro de cada registro que a gramática conseguiu
interpretar, 1.446 de 1.467 receberam candidatos. Material não interpretado continua
preservado e não entra nesse denominador.

908 registros têm candidatos para todos os números interpretados e nenhuma
ressalva de notação; 5 possuem números ainda sem destino, 16 possuem material
residual junto aos candidatos, 6 têm notação ambígua e 14 não têm candidato.
Há 17 registros com resíduos no total (um deles está também entre os sem destino).
Esses estados se referem à localização mecânica, não à certificação da extração.

A integração acrescenta 935 registros navegáveis e 1.892 links, mantendo os
380.751 registros do catálogo experimental. Resultado global: 345.671 registros
com candidatos e 35.080 sem candidatos; 890.528 links. OCRs e bancos canônicos
não foram modificados.

## PG151: números internos do texto grego

A abertura física 687 diz: `Hujusce voluminis col. 9 ; sed require ad numeros
crassiores textui insertos.` Fonte:
`teste/PG151/text/68ac5c7d-63d1-4c33-b041-a86e3994a693-687.txt`.

A coluna PG 9 indica o começo da obra, não o namespace dos localizadores. Os
números remetem à numeração destacada inserida no texto grego. O plano delimita
os arquivos físicos 9–266, com âncoras 1/9, 120/141 e 234/266. Conferência visual
realizada nos fac-símiles `teste/PG151/images/PG151-009.png`, `PG151-141.png` e
`PG151-266.png`. As citações OCR exatas das âncoras estão no plano JSON.

O algoritmo lê blocos de texto principal com maioria de caracteres gregos,
excluindo notas e tradução latina, e exige suporte de sequência crescente.
Marcadores repetidos conservam alternativas. Quando falta um número, os
marcadores imediatamente anterior e posterior delimitam uma janela de até nove
arquivos, sem assumir uma progressão de um número por arquivo. Para marcadores
observados, inclui-se a continuação até o próximo número, quando próxima.

Os números 288 e 271 estão fora da série delimitada; permanecem pendentes,
sem corrigir automaticamente possíveis erros de OCR. O registro cujo localizador
é apenas 288 continua sem candidato; o que contém `193, 271` tem candidato para 193.

## PO009: paginação do fascículo final

A folha física 499 abre os documentos da Igreja Nestoriana e a história de
Barḥadbešabba; o corpo termina em 677, antes das tabelas 678–685. A folha de rosto
é `teste/PO009/text/e408d0d8-83d6-4af6-8456-70f12bcffb93-499.txt`.

Os cabeçalhos trazem uma paginação própria entre colchetes, paralela à paginação
contínua do volume. Exemplos: [9] no arquivo 507; [34] no arquivo 532, ao lado de
522; [179] no arquivo 677, ao lado de 667. A imagem
`teste/PO009/images/PO009-532.png` foi conferida visualmente; os outros dois
exemplos são âncoras de cabeçalho OCR, explicitamente identificadas assim no plano.

O mapa é construído a partir de números observados nos cabeçalhos, limitados ao
fascículo. Marcadores marginais só entram quando têm forma isolada entre colchetes.
Números de linhas marginais e do corpo não participam. Lacunas são interpoladas
apenas entre duas âncoras únicas com progressão física/editorial idêntica. Não há
extrapolação para páginas preliminares nem offset global codificado.

As citações de 678–679 usam listas de páginas, incluindo pequenos intervalos
impressos. Nas tabelas seguintes, subscritos e underscores preservam as subdivisões:
`109₁₁-₁₃ 117₁₂` localiza páginas 109 e 117, não páginas 11 e 13. A localização
da linha permanece opcional e não verificada. `etc.` fica como continuação
indeterminada, mas não impede ler os localizadores posteriores. Vírgulas ambíguas
mantêm ressalvas; não são silenciosamente promovidas a interpretação completa.

Entre os sem candidatos há localizadores 1–5 sem suporte no mapa delimitado,
186, 198 e 9711. Podem envolver notação/OCR/segmentação; não há correção presumida.
O JSONL conserva os rótulos, spans e resíduos para essa investigação futura.

## Reprodução e integração

Use um diretório de saída novo. Não é preciso inferência nem consultar bancos
canônicos. O catálogo de entrada deve conter os registros da extração descrita
em `docs/historico/2026/recuperacao/header_index_opening_recovery.md`.

```bash
python scripts/recover_scoped_body_links.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --plan docs/fixtures/index_rebuild/header_opening_targets.json \
  --out data/index_catalog/header_opening_targets_rebuild

python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/header_opening_targets_rebuild/relations.sqlite
```

O plano seleciona volume, faixa física do índice e namespace, sem depender dos
IDs de extração. Hashes registram proveniência, não bloqueiam recompressão de
imagens. Os spans literais do verbete e da referência são conferidos contra o OCR
atual. Se forem alterados, regenere a extração primeiro. Citações das âncoras
precisam continuar presentes para que o mesmo plano editorial permaneça válido.

Saídas: `relations.sqlite` (WAL), `results.jsonl`, `results.csv`, `summary.json`,
plano copiado e inventário dos arquivos/marcadores. O merge preserva candidatos
anteriores. Nenhum resultado recebe certificação semântica; scores apenas ordenam
força mecânica de evidência. O máximo nesta execução foi 21 arquivos por registro,
considerando registros com várias referências e janelas de continuidade.

Validação: 94 testes focados; repetição independente com mesmo hash lógico;
1.892 caminhos existentes; spans de marcadores observados conferidos contra o
texto literal. Essa conferência não substitui uma amostra de precisão editorial.
