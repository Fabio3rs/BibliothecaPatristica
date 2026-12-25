# Auditoria lexical dos candidatos e versões OCR em todos os volumes

CLI: `scripts/audit_global_index_lexical.py`. Campanha:
`data/index_catalog/global_lexical_versions_001/`. Fontes e bancos anteriores são
somente leitura; a saída é um experimento independente, sem inferência, reparo de
OCR ou promoção de links. O processamento usa `ProcessPoolExecutor`, modo `spawn`,
com20 workers solicitados pelo usuário.

## O que foi generalizado

A consulta a `ocr_versions.db` não fazia parte do levantamento global anterior.
Este adaptador reaproveita a seleção de fontes, ocorrências e candidatos de
`global_targets_20261106_002`, sem reexecutar a descoberta dos288 mil OCRs. Os
grupos das páginas297–299 de PO015 são substituídos pelos377 grupos do catálogo
vertical, preservando as outras fontes do volume. Não se somam as duas extrações.

O domínio inclui todos os407 diretórios de volumes/partes do levantamento, mas
isso **não significa407 índices completos ou407 volumes com pares pesquisáveis**.
Cada volume recebe estado explícito: candidatos auditados, extração selecionada
sem ocorrências candidatas, ou ausência de extração selecionada. As pendências
originais de segmentação e notação continuam em `baseline_group_states`.

Para cada ocorrência:

1. Verifica hash da fonte do índice e o span literal do grupo de referências.
2. Usa o proprietário textual já extraído como consulta, preservando o original.
3. Abre apenas os arquivos candidatos já registrados, exigindo o hash esperado.
4. Procura tokens exatos, normalizados e fuzzy, com os mesmos critérios da auditoria
   PO015. Um índice por vocabulário e Levenshtein em RapidFuzz evitam percorrer
   repetidamente todas as posições impossíveis. Há teste de equivalência ao matcher PO.
5. Se o rótulo inteiro não ocorrer, registra separadamente a presença só do primeiro
   token. **Em verbetes temáticos esse token pode ser uma palavra genérica**, não um
   nome; `first_token_only_evidence` é pista fraca, não confirmação semântica.
6. Para cada arquivo sem correspondência atual, consulta o histórico do volume
   **de destino**, incluindo referências entre volumes como PL010→PL009 e PG104→PG103.
7. Pesquisa leituras cadastradas no mesmo volume e página física. O hash da imagem
   registra identidade de bytes, mas sua divergência não impede busca textual:
   reextração/compressão pode mudar os bytes da mesma página. Continua verificando
   a integridade do texto e separando texto idêntico ao atual e formatos não suportados.

O histórico usa `mode=ro`, `query_only` e uma transação de leitura por worker.
Nenhuma votação entre versões: cada acerto tem seu próprio ID, modelo, hash,
snapshot, span e snippet. Snapshots são gravados apenas para versões com acertos;
o inventário registra todas as versões consultadas. Não se concatenam pedaços
de modelos diferentes para formar artificialmente uma correspondência.

## Estados e denominadores

`current_exact/normalized/fuzzy` descrevem alguma evidência no OCR atual.
`historical_exact/normalized/fuzzy` significam que **nenhum candidato teve acerto
atual**, mas algum ganhou evidência histórica. Se um candidato atual já deu acerto
e outro só ganhou no histórico, a ocorrência permanece `current_*`; o ganho por
arquivo aparece em `history_added_candidate_files`.

`no_candidate_files` é bloqueio anterior à busca. `no_lexical_match` significa que
os textos disponíveis pesquisados não deram acerto; consultar também `history_state`,
pois o histórico pode estar ausente. Imagem local indisponível não bloqueia a
consulta às versões registradas. `target_incomplete`
preserva falta/alteração/formato não suportado de destino. Uma ocorrência positiva
também pode ter outros candidatos não lidos, listados em `candidate_files_not_read`.

Não confundir:

- Ocorrência numérica candidata e verbete impresso: há vários tokens por grupo.
- Correspondência lexical e pessoa/assunto corretamente identificado.
- Mapa documentado e coincidência numérica com namespace ainda desconhecido.
- Fonte processada e cobertura integral do índice impresso.

Os resultados conservam três camadas: `documented_profile`,
`unmapped_namespace_screen` e `po015_catalog`. Um acerto de palavra **não** altera
o estado numérico. `verified=false`, `import_ready=false`; linha editorial não
inferida. O universo mistura nomes, assuntos e outras famílias, não apenas índices
onomásticos certificados.

## Layout e desempenho

Reutiliza os leitores de blocos existentes. Fora de PO015, um bloco latino de texto
principal continua sendo corpo: não é automaticamente rotulado como tradução.
Notas, aparato e demais blocos mantêm tipos separados; texto Tesseract puro fica
`unsegmented`. Cabeçalhos e atributos XML não são nomes encontrados no corpo.
Não usa bbox LLM para recorte ou para certificar linha impressa.

Cada worker escreve exclusivamente o diretório do seu volume. O coordenador agrega
os resultados em `audit.sqlite`, WAL, evitando20 escritores no banco central.
Caches limitados de arquivos, imagens e versões reduzem I/O. As consultas usam o
índice `(volume_id,page_num)` do histórico. `is_current` não substitui comparação
por hash. A leitura do filesystem não é um snapshot atômico; os hashes registram
os bytes observados e fontes de índice são revalidadas ao final de cada volume.

## Reprodução

```bash
python scripts/audit_global_index_lexical.py \
  --survey data/index_entry_parser/global_targets_20261106_002 \
  --catalog data/index_catalog/po015_names_002 \
  --versions-db data/ocr_versions.db \
  --workers 20 \
  --out data/index_catalog/global_lexical_versions_proxima
```

Para desenvolvimento, repetir `--volume PG069 --volume PO015`, reduzindo a população.
A saída deve ser nova. Não há retomada automática nesta versão; outputs parciais
por volume e `progress.json` permitem diagnosticar interrupções. Erros de worker
são capturados e causam saída não zero, sem ocultar volumes incompletos.

Após corrigir um OCR, regenerar primeiro a seleção/mapeamento que o utilizava.
Esta auditoria rejeita hashes obsoletos; não relocaliza referências automaticamente.
O teste verifica que coincidências sem namespace continuam assim mesmo quando
uma versão histórica encontra a palavra.

Saídas:

- `summary.json`, `by_volume.csv`, `report.md`: denominadores e resultados.
- `audit.sqlite`: tabelas `volumes`, `evidence`, `metadata` e índice por volume/status.
- `volumes/VOLUME/evidence.jsonl`: todas as ocorrências da população examinada.
- `targets.jsonl`: fontes de destino lidas ou bloqueadas, com hashes.
- `version_inventory.jsonl`: versões pesquisadas e exclusões por causa.
- `version_sources/`: snapshots das versões com evidência adicional.
- `config.json`, hashes por volume, `execution.jsonl`: reprodução e acompanhamento.

Nenhum teste exige acesso pago ou inferência. As regressões cobrem normalização,
fuzzy, spans, hashes, ambiguidade de qualificadores, referências entre volumes,
substituição explícita do catálogo PO015 e ausência de escrita nos bancos-fonte.

## Resultado da execução integral

407/407 volumes concluídos,20 processos distintos, nenhuma falha de worker e
nenhuma fonte de índice alterada durante a leitura.73 testes focados passaram.
O SQLite experimental passou por `quick_check`.

| Cobertura | Volumes/partes |
|---|---:|
| Com ocorrências na população da auditoria | 194 |
| Com extração selecionada, sem ocorrências elegíveis | 127 |
| Sem extração selecionada | 86 |
| Total | 407 |

Dos194 com ocorrências,190 tinham arquivos candidatos a tentar ler;187 chegaram
à consulta do histórico. Os demais não devem aparecer como índices sem nomes
ou como falhas de busca semântica: há bloqueios anteriores à localização.

| Estado das ocorrências | Total |
|---|---:|
| Alguma evidência no OCR atual | 35.399 |
| Sem acerto atual, com evidência histórica adicional | 2.078 |
| Sem correspondência lexical nos textos pesquisados | 116.504 |
| Sem arquivos candidatos | 85.327 |
| Destinos com leitura/formato incompleto e sem acerto | 687 |
| Total | 239.995 |

O denominador reúne234.226 tokens da peneira numérica,5.392 ocorrências dos perfis
documentados e377 grupos do catálogo PO015. Nenhuma inferência de que esses itens
equivalham a239.995 verbetes ou referências impressas certificadas.

### Correspondência integral versus apenas primeira palavra

| Melhor fonte do acerto | Rótulo completo em tokens | Somente primeiro token |
|---|---:|---:|
| OCR atual | 1.918 | 33.481 |
| Histórico, sem acerto atual | 173 | 1.905 |
| Total | 2.091 | 35.386 |

Os173 novos grupos com rótulo integral se dividem em46 exatos,22 normalizados e105
fuzzy. Os2.078 ganhos históricos totais se dividem em348 exatos,780 normalizados
e950 fuzzy, incluindo os casos fracos de primeiro token.

**O grosso dos acertos globais é parcial.** Isso impede apresentar37.477 ocorrências
com alguma evidência como37.477 links resolvidos. O catálogo PO015, com lemas mais
delimitados, reproduziu exatamente o resultado anterior:253 grupos com evidência
atual,12 adicionais no histórico,48 sem acerto e64 sem arquivo candidato.

### Histórico e problemas de leitura

Foram consultados134.026 IDs únicos de `ocr_versions.db`:

-84.051 leituras alternativas pesquisadas;
-27.719 registros idênticos ao OCR atual;
-21.667 registros com hash de imagem diferente, excluídos pela regra antiga;
-589 formatos históricos não suportados, excluídos.

Houve32.361 caminhos de destino distintos tentados. O log por volume contém32.234
leituras aceitas e130 rejeições por formato; essa soma conta três caminhos em mais
de um contexto de volume. As130 rejeições contribuem para687 ocorrências sem
resultado completo. `diagnostics.json` preserva essas distinções.

Entre os maiores ganhos históricos: PL05864 ocorrências (5 integrais), PL22164
(1 integral), PG10457 (8 integrais), PL01053 (0 integrais), PG03349 (1 integral),
PG10941 (2 integrais), PL21840 (2 integrais). São prioridades para qualificar
consultas e conferir evidências, não ranking de links certificados.

Não foi feita nova conferência visual global. A auditoria é lexical e mecânica;
nenhuma versão OCR foi declarada melhor integralmente. O próximo ROI é separar
nomes/qualificadores confiáveis dos proprietários longos ou genéricos e tratar os
formatos bloqueados, preservando os173 novos apoios integrais para revisão.
Essa execução v1 usou um filtro de igualdade de bytes excessivo. Os números acima
são preservados como baseline e não representam todo o histórico pesquisável.

Consulta reproduzível das métricas mais importantes:

```sql
SELECT status, count(*) AS ocorrencias,
       sum(coalesce(json_extract(evidence_json,'$.full_label_evidence'),0)) AS integrais,
       sum(coalesce(json_extract(evidence_json,'$.first_token_only_evidence'),0)) AS parciais
FROM evidence GROUP BY status;
```

## Correção v2: identidade física e histórico de alterações do corpus

A busca usa `(volume_id, page_num)`. Não considera mudança de hash prova de troca
histórica da página. A compressão não é diagnosticada automaticamente: a identidade
fica registrada como `volume_page_registration`, sem afirmar igualdade visual.
`same_image_bytes` informa quando a igualdade de bytes foi de fato constatada.
Ausência ou ambiguidade da imagem local também não impede pesquisa no texto histórico.

Fontes documentais consultadas:

- `docs/historico/2026/multimodal/alphabetical_cli_missing_volumes_review.md`: os dois volumes ausentes do
  inventário alfabético eram PL020 e PL124. Essa contagem não é a contagem histórica
  de todas as fontes substituídas.
- `docs/historico/2026/ocr/recorte_pl020_tomo_xxi_2026-09-04.md`: PL020 conserva 1–611. O trecho
  612–1223 era o tomo XXI incorporado e pode continuar no histórico OCR. Não é
  candidato de PL020 e não recebe remapeamento automático para PL021, cuja
  digitalização é independente. A exceção é aplicada mesmo com hash igual.
- `data/volume_similarity_audit/defective_volume_cleanup_manifest.json` e
  `docs/historico/2026/ocr/plano_expurgo_reprocessamento_volumes_defeituosos_2026-09-02.md`: registram
  substituições anteriores em PG024, PG031, PG084, PG116 e PL124. Nesses volumes,
  sem hash igual, a busca é permitida com `replacement_source_needs_review`.
  Isso não afirma que o registro seja antigo/incorreto: o expurgo pode já tê-lo
  eliminado. Apenas não certifica a geração da fonte sem evidência adicional.

Cada acerto histórico e cada registro do inventário carregam `page_identity`.
Não há promoção de links ou transferência de spans entre versões. Os hashes do
conteúdo textual continuam protegendo proveniência e offsets; os hashes das
fontes atuais continuam detectando quando o baseline precisa ser regenerado.

A campanha corrigida grava `data/index_catalog/global_lexical_versions_002/`,
com 20 workers e os mesmos inputs da baseline. A regressão de PO015 e a global
passaram em conjunto com os testes de catálogo, parsing e mapas: 78 testes.

### Resultado da repetição global v2

Concluídos 407/407 volumes com 20 processos, sem falhas. Mesma população de
239.995 ocorrências; comparação por ID em `global_lexical_versions_002/comparison.json`
e `comparison_changes.jsonl`, com detalhamento por volume no CSV correspondente.

| Medida | v1 | v2 |
|---|---:|---:|
| Leituras históricas pesquisadas | 84.051 | 105.713 |
| Registros barrados por diferença de hash da imagem | 21.667 | 0 |
| Ocorrências sem acerto atual, com evidência histórica | 2.078 | 2.480 |
| Ocorrências com rótulo completo, considerando ambas as fontes | 2.091 | 2.105 |
| Ocorrências sem correspondência lexical | 116.504 | 116.102 |

Das 21.667 versões liberadas, 21.662 tiveram texto alternativo pesquisado e cinco
eram textualmente idênticas ao OCR atual. Todas as 21.667 ficaram em
`volume_page_registration`; nesta população não foi necessário classificar
nenhuma versão divergente como `replacement_source_needs_review`.

Foram 402 novas ocorrências com evidência (14 integrais e 388 somente primeiro
token). Outras 51 tiveram alteração do melhor método lexical. Não houve perda de
rótulo completo nem alteração de status dos acertos no OCR atual. Isso não mede
acerto semântico dos destinos. PO015 permaneceu com 12 ganhos históricos; o ganho
foi em outros volumes. Os 589 formatos históricos não suportados continuam pendentes.

Uma amostra determinística de novos resultados em 40 volumes verificou 47 spans
históricos, hashes dos snapshots e spans das referências de origem: zero erros.
É validação de proveniência, não nova certificação visual. Os 78 testes passaram.
Nenhuma chamada de inferência, atualização de OCR ou alteração do banco principal.
