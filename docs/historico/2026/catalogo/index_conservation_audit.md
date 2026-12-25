# Auditoria independente de conservação do OCR

`scripts/audit_index_conservation.py` audita as páginas completas das regiões
recuperadas, incluindo arquivos sem resultado do parser. A enumeração dos caracteres
e números parte do OCR original, não da lista de verbetes extraídos.

O escopo desta execução são as 86 regiões de `orphan_recovery_all_004`, em 53
volumes. Não é uma auditoria de completude dos 407 volumes ou do impresso inteiro.

## Execução reproduzível

```bash
python scripts/audit_index_conservation.py \
  --recovery data/index_entry_parser/orphan_recovery_all_004 \
  --parser-run 1dfc8043e93e40a1b773d32824d8364e \
  --workers 20 --seed 20261105 --verbose \
  --experiment-db data/index_entry_parser/conservation_audit.sqlite \
  --out data/index_entry_parser/conservation_audit_next
```

O diretório de saída precisa ser novo. SQLite do parser e banco principal são
abertos com `mode=ro` e `query_only=ON`. Somente o banco experimental de auditoria
recebe escrita, em WAL, pelo coordenador. Não há importação, reparo automático,
alteração de OCR, embeddings ou inferência via API.

## Conservação e camadas de qualidade

As regiões são os envelopes das partes das páginas que deram origem às propostas,
não apenas os spans já consumidos por verbetes. Nos blocos conhecidos do OCR,
contabilizam-se caracteres não brancos, excluindo tags XML. Entidades permanecem
literais, portanto não são contagens de caracteres impressos/renderizados.

Categorias mutuamente exclusivas:

- `consumed_by_candidate`: coberto por exatamente um candidato com span/hash válido;
- `editorial_candidate`: cabeçalho, nota ou outro papel editorial sugerido pelo OCR;
- `residual`: dentro da região, sem consumo por candidato ou papel editorial;
- `duplicate_consumption`: coberto por mais de um candidato;
- `entry_editorial_overlap`: candidato sobre região classificada como editorial;
- `region_overlap`: duas propostas regionais sobre o mesmo material;
- `outside_region`: texto conhecido da página fora das regiões em análise.

Texto fora dos wrappers reconhecidos é inventariado separadamente, com spans,
como `unrecognized_or_metadata_text_not_assumed_printed`. Pode ser conteúdo perdido
pelo leitor ou metadado do OCR; não é descartado nem declarado impresso.

Os tokens numéricos são enumerados sem decidir se representam página, linha, tomo,
data ou capítulo. A auditoria distingue números no grupo de referências, dentro do
verbete mas fora daquele grupo, editoriais ou residuais. Isso não é contagem de
ocorrências materiais interpretadas.

Sinais de segmentação incluem tamanho, densidade numérica, múltiplos inícios
aparentes, números anteriores ao grupo de referências, spans incompatíveis,
continuação sem pai e contexto não encontrado na página (que ainda exige busca
entre arquivos). Inversão de inicial alfabética só é observada
para iniciais latinas curtas em regiões classificadas como onomásticas/léxicas e
dentro do mesmo bloco; não se presume ordem alfabética em `TITULUS` ou `CAPUT`.

Cada registro mantém estados separados para região, segmentação, lema/contexto,
referência impressa, edição, destino e semântica. Ausência de alerta não vira
validação. Nenhum registro autoriza promoção de destino nesta auditoria.

## Artefatos

- `coverage.jsonl`: partição dos spans textuais com categoria, hash e snippet;
- `residuals.jsonl`: resíduos e conflitos para inspeção;
- `unclassified_markup.jsonl`: texto fora dos wrappers conhecidos;
- `numeric_tokens.jsonl`: números literais com spans/contexto e estado de consumo;
- `entry_quality.jsonl`: sinais e estados independentes por candidato;
- `page_summary.json`: resumo por página, inclusive ausência de execução do parser;
- `boundary_review.json`: as 65 aberturas desconhecidas com sinais vizinhos;
- `independent_sample.json`: seleção por fonte/coleção, independente dos candidatos;
- `old_snapshot.json`, `reconciliation.json`: confronto por origem com o banco atual;
- `manifest.json`, `summary.json`, `report.md`: configuração, versão, resultados.

No confronto antigo/novo, exige-se a mesma origem (volume e basename OCR) e
literal compatível; nomes iguais em páginas diferentes não são correspondência.
Ocorrências repetidas permanecem ambíguas. Destinos e referências anteriores são
preservados no relatório quando existe correspondência de origem. A ausência de
correspondência não é exclusão válida nem evidência de melhoria.

## Resultado de 5 de novembro de 2026

Execução final: `data/index_entry_parser/conservation_audit_003/`.

| Medida | Total |
|---|---:|
| Páginas das regiões examinadas | 480 |
| Sem resultado no experimento do parser | 191 |
| Sem candidatos, incluindo páginas nunca processadas | 198 |
| Candidatos examinados, incluindo páginas vizinhas já processadas | 29.785 |
| Candidatos da fila recuperada examinados | 28.466 / 28.466 |
| Candidatos da fila com algum sinal heurístico | 9.390 |
| Caracteres consumidos por candidatos | 1.514.637 |
| Caracteres editoriais candidatos | 29.640 |
| Caracteres residuais dentro das regiões | 1.525.128 |
| Tokens numéricos residuais ou parcialmente consumidos | 54.701 |
| Sobreposição de candidatos/regiões detectada | 0 |

Dos caracteres residuais, 1.240.803 estão nas páginas sem execução do parser e
284.325 em páginas com resultado. Portanto, parte importante da lacuna é a expansão
regional ainda não acompanhada de extração. Também há falhas de segmentação reais.

Na fila de 28.466: 288 candidatos têm múltiplos inícios aparentes; 8 são longos;
40 têm alta densidade numérica; 3.524 começam como continuação sem contexto-pai;
9.032 têm números antes do grupo de referências. As contagens se sobrepõem.
Não são contagens de erros comprovados: muitos números romanos podem ser tomos
legítimos. No conjunto ampliado de 29.785, dos 9.559 alertas numéricos, 6.177
contêm somente romanos e 3.382 incluem arábicos/subscritos.

Entre as 65 aberturas desconhecidas, 26 apresentam sinais de alternância de
cabeçalhos, 14 têm fragmentos adjacentes e 25 continuam exigindo investigação
da origem. Nenhuma região foi fundida automaticamente.

O snapshot atual de `alphabetical_indices.db` tinha 18.209 entradas e nenhuma com
origem coincidente com essas páginas auditadas. Esta rodada não permite calcular
concordância ou regressão contra o banco principal. Não houve fallback por nome.

## Conferência visual e amostra independente

Foram examinados 11 fac-símiles nesta rodada. Três páginas foram selecionadas
com seed 20261105 a partir do inventário de fontes, antes de consultar os resultados
dos candidatos. As transcrições foram congeladas antes do confronto com o parser.
Arquivos em `data/index_entry_parser/coverage_visual_audit_001/` contêm caminhos,
hashes, limites e incertezas. São leituras de agentes, não verdade-terreno humana.

- **PG046/636:** seção Q completa, seis parágrafos impressos. Uma leitura numérica
  incerta foi excluída do confronto estrito. Entre os cinco parágrafos restantes,
  um foi dividido entre candidatos e quatro aparecem dentro de candidatos maiores.
  Exemplo: as referências `758` e `774` de `Quadraginta` foram anexadas ao candidato
  que contém `Quærere`; `Quaternarius` e `Quid` também aparecem concatenados.
- **PL217/589:** coluna esquerda completa, 84 incipits. A página não tinha sido
  executada no experimento do parser. 54 unidades certas têm correspondência literal
  normalizada no OCR, 21 apresentam divergência/ausência e 9 têm incerteza visual.
  Divergência literal não significa automaticamente omissão: inclui dígitos lidos
  diferentemente. A omissão de `Cum nostris dudum, XVI, append. 6.` foi observada
  diretamente no fac-símile.
- **PO025/818:** a coluna direita tem 22 entradas visualmente enumeradas; dez
  estão ausentes no OCR segundo a inspeção. Os lemas siríacos não foram transcritos
  com segurança. A amostra permanece incompleta e não participa de métrica exata.
- **PL218/PL219:** oito fac-símiles dirigidos confirmaram alternância de cabeçalhos
  em índices contínuos. Há abertura interna de CXIX em PL219/666 e de CXXII em
  PL219/684. PL218/672 contém transição real para XXVI; ela deve permanecer separada.
  `CAPUT`, `TITULUS` e classes A–F não são automaticamente divisões alfabéticas.

Confronto reproduzível das duas transcrições completas:

```bash
python scripts/compare_index_visual_reference.py \
  --reference data/index_entry_parser/coverage_visual_audit_001/PG046_636_blind_visual.json \
  --reference data/index_entry_parser/coverage_visual_audit_001/PL217_589_blind_visual.json \
  --parser-run 1dfc8043e93e40a1b773d32824d8364e \
  --out data/index_entry_parser/visual_comparison_next.json
```

O comparador normaliza somente tags, whitespace, hifenização de quebra de linha e
ligaturas latinas. Não altera dígitos nem usa similaridade fuzzy para declarar acerto.
Identifica parágrafo contido em candidato maior separadamente de segmentação exata.

## OCR alternativo e próximos reparos

`alternative_ocr_audit.json` registra consultas indexadas somente leitura a
`ocr_versions.db` e `tesseract.db` para as três páginas da amostra. Em PL217/589,
leituras anteriores **da mesma imagem SHA256** preservam `Cum nostris dudum`:
`ocr_results.id=509174` e `1115982`, além do cache Tesseract. O registro atual
`705422` não preserva o incipit. A referência completa ainda precisa de alinhamento
com o fac-símile; não foi substituída automaticamente.

Prioridade sugerida: corrigir o tratamento de cabeçalhos alternados e fronteiras
internas; recuperar em staging omissões comprovadas do OCR; extrair as páginas
expandidas ainda não processadas com perfis adequados; corrigir segmentação e
atribuição e repetir esta auditoria. Só depois ampliar os localizadores.

94 testes locais passaram, sem API. Precisão/recall de verbetes, referências e
completude do impresso permanecem `null`: contagens mecânicas e uma pequena amostra
de agentes não justificam uma certificação global.
