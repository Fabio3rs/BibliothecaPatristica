# PG046/635: segmentação conferida e continuações

Rodada de 2026-11-05, parser `literal-index-rows-v6`. Imagens integrais de
PG046/635 e 636 examinadas; nenhum recorte baseado em bbox do OCR. Foram
consultados os snapshots existentes de versões da mesma imagem em
`data/index_entry_parser/pg046_ocr_variants_001/`, incluindo Tesseract. O hash
da fonte 635 permanece igual ao inventário dessas versões.

## Diagnóstico

Vários grupos impressos independentes foram reunidos pelo OCR sem linhas em
branco. O grupo iniciado por `Pacifici` continha, entre outros, `Pacificus`,
`Palmæ`, `Palpebræ`, `Panis`, `Paracleti`, `Pascha` e `Paupertas`. O grupo
`Psalmodia` também continha `Psalterium`, `Pudor`, `Pugnæ`, `Pulcheriæ` e o
fragmento inicial de `Pulchritudo`.

Nem toda repetição ou maiúscula é um novo verbete: grupos como `Operationes`,
`Oratio`, `Panis` e `Principium` mantêm cláusulas internas. A correção usa inícios
conferidos visualmente, não uma regra geral de dividir em cada maiúscula.

Há outro defeito independente: letras A/B/C/D de referências foram removidas
do corpo e acumuladas em blocos marginais repetitivos. A segmentação não repara
isso. Algumas leituras numéricas também divergem entre OCR e imagem. Nenhuma
letra ou número foi acrescentado, corrigido ou herdado automaticamente.

## Implementação

- `tools/indexing/segmentation_reviews.py`: manifesto
  `index-segmentation-reviews-v1` com o parágrafo completo, inícios revisados,
  spans, hashes de OCR/imagem e evidência visual. Exige preservação do parágrafo
  inteiro; rejeita início no meio de linha, fonte alterada, duplicações e limites
  fora da região. É uma revisão dirigida do assistente, não gold humano.
- Parser literal: particiona somente os oito parágrafos explicitamente
  revisados. Emite grupos completos como `visually_delimited_group`, com
  `reference_reading=not_verified`, e conserva caudas incompletas como resíduo.
  Não força reparos de pontuação para tornar um grupo extraível.
- Executor regional: opções `--page` e `--segmentation-reviews`; inclui hashes
  da revisão/código no fingerprint e copia o manifesto para o staging.
- Detector de continuidade entre colunas: propõe uma ligação quando há
  fragmento hifenizado no fim de um bloco e continuação minúscula no seguinte,
  dentro da mesma região. Preserva dois spans; nunca aplica a ligação sozinho.

O manifesto de revisão está em
`data/index_entry_parser/pg046_635_segmentation_visual_001/reviews.json`.

## Resultado

Execução `e13e934eaec94a68849fa77047dc6bc4`, banco experimental WAL
`data/index_entry_parser/pg046_segmented_groups.sqlite`, artefatos em
`data/index_entry_parser/pg046_635_segmented_002/`.

| Medida — apenas PG046/635 | Antes | Depois |
|---|---:|---:|
| Unidades candidatas | 24 | 96 |
| Caracteres residuais não brancos | 2.106 | 589 |
| Tokens numéricos residuais | 98 | 20 |
| Grupos literais de referências | 98 | 136 |

18 unidades anteriores permanecem idênticas; seis grupos amplos foram
subdivididos. Os **98 grupos de referências anteriores permanecem presentes**,
com os mesmos literais, spans e textos proprietários. Outros 38 grupos de
referências foram recuperados do resíduo. Não houve consumo duplicado.
`reference_conservation.json` registra essa comparação, que não depende dos IDs.

O aumento de unidades não significa 72 novos verbetes comprovados. Inclui
desagregação de material já representado e fragmentos que ainda exigem contexto.
Leituras numéricas e subdivisões continuam sem certificação geral.

As outras 22 páginas da amostra mantiveram 3.684 unidades e os mesmos resíduos,
incluindo a correção humana de `optima` e as 11 continuações revistas de PL217.
Evidência em `other_pages_regression.json`. A reexecução principal se restringiu
a 635; isso evita usar os spans antigos de 637, cuja fonte mudou.

## Continuações e resíduos restantes

`visual_fragment_links.json` registra duas relações conferidas nas imagens:

1. `Peccati causa quæ-` → `nam sit, II, 26 et seqq.`, entre as duas colunas de
   635. O detector produz a hipótese lexical `quænam`; os dois spans continuam
   separados e não há transferência automática de referências.
2. `Pulchritudo corporis et membrorum Christi laudatur` →
   `et mystice explanatur, I, 1054, D et seqq.`, de 635 para 636. A entrada
   seguinte `Pulchritudo quid` não faz parte do fragmento selecionado.

Restam três resíduos: `Peccata ... Peccati causa quæ-`, o grupo `Psalmi`
(que termina em `Psalmus quid 494.`, sem vírgula reconhecida pelo parser) e o
fragmento de `Pulchritudo`. Montagem de uma entrada com várias fontes, reparo de
localizadores e reposição de letras editoriais continuam como etapas separadas.

## Repetir

```bash
python scripts/reextract_regional_rows.py \
  --volume PG046 --page 635 \
  --recovery data/index_entry_parser/orphan_recovery_all_004 \
  --baseline-db data/index_entry_parser/paragraph_rows.sqlite \
  --baseline-run e1a75d752efa4088a7b649c87e839f7a \
  --segmentation-reviews data/index_entry_parser/pg046_635_segmentation_visual_001/reviews.json \
  --experiment-db data/index_entry_parser/pg046_segmented_groups.sqlite \
  --workers 20 \
  --out data/index_entry_parser/pg046_635_segmented_proxima
```

Use saída nova. A seleção tem uma tarefa principal; o limite de 20 workers não
implica executar 20 inferências. Não houve chamada de API, mutação de OCR ou dos
bancos de origem. `import_ready=false`.

175 testes passaram na suíte focada. Novas regressões cobrem partição com cauda
incompleta, preservação de literais, revisão inválida/desatualizada, sobreposição,
limite editorial, cabeçalho entre blocos e proposta sem aplicação automática.
