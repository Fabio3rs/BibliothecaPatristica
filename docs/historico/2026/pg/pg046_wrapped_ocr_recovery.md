# PG046: parágrafos quebrados e versões alternativas de OCR

Rodada de 2026-11-05. Fac-símiles integrais de PG046/635 e 637 examinados
visualmente. Bancos `data/ocr_versions.db` e `data/tesseract.db` abertos com
`mode=ro` e `query_only=ON`; nenhuma inferência ou alteração de fonte.

## Achados na imagem

- PG046/635: letras de subdivisão impressas foram retiradas de vários
  localizadores do corpo do OCR. `Oliva ... I, 566, A.` e `Opera ... I, 622, B.`
  têm propostas de recuperação pontual, corroboradas pela versão 567075 da mesma
  imagem e pela inspeção visual. Não houve aplicação ao OCR ou banco.
- PG046/635: `Peccati causa quæ-` no fim da coluna esquerda continua em
  `nam sit, II, 26 et seqq.` na coluna direita. Foi registrada proposta de ligação
  com dois spans; não se transferiram referências nem se juntaram registros.
- PG046/637: após a inspeção inicial inconclusiva, o usuário confirmou **optima**
  em `Turris in qua [ilegivel] spolia ...`. A confirmação foi registrada no staging
  exclusivamente para essa palavra. Os números seguintes continuam sem certificação;
  inicialmente a proposta não foi aplicada ao OCR original nem ao banco.
  Posteriormente o usuário corrigiu o arquivo para `optima`; a reextração
  mecânica confirmou a recuperação de `Turris`. A auditoria atualizada está em
  `data/index_entry_parser/extraction_pending_after_optima_001/`. Nenhuma alteração
  foi aplicada ao banco; a confirmação humana continua restrita à palavra.
- Oito grupos, incluindo `Operationes`, `Oratio`, `Sponsa`, `Substantia` e
  `Tabernaculi`, tiveram a disposição de parágrafo conferida na imagem. Esta
  conferência dirigida não certifica todos os algarismos nem constitui amostra
  cega ou gold humano.

Evidência por fonte, imagem, hash, span e citação:
`data/index_entry_parser/pg046_ocr_variants_001/visual_recovery_proposals.json`
e `visual_paragraph_checks.json`.

## Comparação das versões

Novo utilitário: `scripts/audit_index_ocr_variants.py`. Reutiliza o leitor de
blocos e a conexão readonly existentes. Exporta snapshots exatos, inventário e
diferenças tokenizadas com spans em ambos os textos. A normalização aceita
espaços, hifenização, ligaduras e acentos; não corrige números.

Foram encontrados 12 registros OCR para as duas páginas. Dez têm o mesmo SHA256
da imagem local e hash de texto íntegro; dois registros de imagem diferente
foram excluídos do alinhamento. Entre os dez estão duas versões idênticas aos
arquivos atuais. Há quatro registros Tesseract dentro de `ocr_versions.db`;
o cache `tesseract.db` não tem registro para os hashes dessas duas imagens.

O alinhamento produziu 982 diferenças entre versões, 330 envolvendo números.
Essas são ocorrências de diferença por comparação, com repetições entre versões,
não 982 erros comprovados. Sequências repetidas podem produzir alinhamentos
ambíguos. Letras separadas em blocos marginais são excluídas da comparação de
texto principal: uma diferença não prova, sozinha, omissão da página inteira.
Nenhuma versão é escolhida como verdade por ser mais nova ou por consenso.

```bash
python scripts/audit_index_ocr_variants.py \
  --volume PG046 --page 635 --page 637 \
  --out data/index_entry_parser/pg046_ocr_variants_proxima
```

Saídas: `manifest.json`, `inventory.json`, `sources/`,
`variant_differences.jsonl`, `summary.json`, `report.md`. O diretório precisa
ser novo e estar fora do corpus. A CLI não importa módulos que inicializam ou
migram bancos de origem. Snapshots do cache, quando existentes, preservam o
payload serializado sem presumir sua estrutura textual.

## Correção mecânica do parser

`literal-index-rows-v3` conserva grupos separados por linhas em branco em
blocos analíticos com várias hifenizações. Reutiliza o delimitador de parágrafos
existente, mantém offsets sobre o texto original e retém os proprietários locais
de cada grupo de referências.

Esses registros têm `unit_kind=ocr_paragraph_group` e
`quality.segmentation=pending_printed_boundaries`. Um grupo pode conter mais de
um verbete impresso: não é promovido a lema único confirmado. Fragmentos sem
localizador final e trechos com marcação de ilegibilidade continuam residuais.
Um bloco sem separadores suficientes continua pendente. Não há junção automática
entre colunas ou páginas, nem substituição de leitura por outra versão.

Rodada `data/index_entry_parser/paragraph_rows_001/`, run
`e1a75d752efa4088a7b649c87e839f7a`, banco separado
`data/index_entry_parser/paragraph_rows.sqlite`, WAL:

| Arquivo físico | Grupos antes | Grupos agora | Caracteres residuais antes | Depois |
|---|---:|---:|---:|---:|
| PG046/635 | 0 | 24 | 5.800 | 2.106 |
| PG046/637 | 0 | 80 | 6.453 | 118 |

Os 104 grupos recuperam 10.029 caracteres não brancos para estruturação
experimental. A contagem mede conservação, não recall de verbetes. Não foram
encontrados spans inválidos, sobreposição de consumo ou proprietários fora das
entradas. As outras 21 páginas da rodada anterior mantiveram todos os campos
de material extraído e resíduos, exceto IDs regenerados pela nova versão e o
novo metadado `unit_kind`.

```bash
python scripts/reextract_regional_rows.py \
  --recovery data/index_entry_parser/orphan_recovery_all_004 \
  --baseline-db data/index_entry_parser/regional_rows.sqlite \
  --baseline-run a351f3e12cf64e98891281e40364234b \
  --experiment-db data/index_entry_parser/paragraph_rows.sqlite \
  --workers 20 --out data/index_entry_parser/paragraph_rows_proxima
```

117 testes passaram, incluindo novas regressões de parágrafos, cabeçalhos de
uma letra, hash de imagem diferente, hash textual inválido, payload de cache,
normalização com spans e preservação dos bancos readonly. As comparações visuais
anteriores de PG046/636 e PL217/589 foram repetidas sem regressão.

Próximo tratamento: delimitar os grandes grupos de PG046/635 com evidência de
parágrafos impressos, aplicar apenas em staging as leituras pontuais revisadas
e representar continuações entre colunas com fragmentos de origem separados.
