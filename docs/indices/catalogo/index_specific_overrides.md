# Overrides específicos dos índices: registro para preservação

Este documento reúne as decisões específicas identificadas na auditoria das 13
camadas do catálogo de 2026-11-06. O registro estruturado está em
[`fixtures/index_rebuild/overrides/registry.json`](../../fixtures/index_rebuild/overrides/registry.json).
Cada grupo informa escopo, regra, estado, arquivos, consumidor, evidência e
dependências restantes. Não é um inventário de todos os experimentos já realizados.

## O que salvar

Salve este documento, `index_campaign_regeneration.md` e **todo o diretório
`docs/fixtures/index_rebuild/`**. Inclua também os quatro planos de seções em
`docs/fixtures/` e o perfil `docs/examples/literal_target_links/pg104_photius_ab.json`.
A lista exata, incluindo a documentação de origem, está em
[`fixtures/index_rebuild/overrides/save_manifest.json`](../../fixtures/index_rebuild/overrides/save_manifest.json),
com caminhos relativos, tamanhos e SHA-256.

Os documentos e JSONs podem ser salvos junto do código. Não dependem de um banco
para consultar as decisões. Os scripts consumidores também precisam ser
preservados/versionados; este conjunto documental não contém uma cópia deles.
Nenhuma correção foi aplicada ao catálogo ou ao OCR durante esta organização.

## Decisões registradas

| Caso | Decisão e alcance | Estado |
|---|---|---|
| Seleção dos parsers | Segundo run substitui o primeiro para a mesma página; 3.279 páginas | Seleção aplicada, replay comprovado |
| PG141 e PL123 | Quatro caminhos antigos substituídos pelos caminhos já documentados | Aplicado ao replay; não altera o texto |
| PG046/PL217 | 23 versões explícitas: 22 substituições e reinclusão de PG046/637 após a correção `optima` | Seleção aplicada; ainda depende dos artefatos de página |
| PG046/635–636 | `Peccati` entre colunas e `Pulchritudo` entre páginas | Montagem de layout aplicada; leitura numérica não certificada |
| PG046/629,631 | Leituras propostas `805 → 803` e `265 → 263` | **Propostas não aplicadas** |
| PL101/728 e PG122/773 | Quatro ocorrências recuperadas visualmente, com leituras alternativas | Staging; revisão do assistente, não gold humano |
| PG069 | Numeração interna em tipos maiores; âncoras 138→128 e 160→144, janela corporal 80–210 | Perfil delimitado; não cobre a obra toda |
| PL010/PL009 | Tomos I e II de Hilário associados a PL009 e PL010; paginação de Verona | Perfil delimitado com folha de rosto/aviso editorial |
| PG110 | Página/linha da edição Petropolitana | Perfil delimitado; não transferir a Leo/Cedreno |
| PO022 | Paginação entre colchetes de Severo, corpo 213–312 | Perfil delimitado; exclui Macário |
| PG104 | Propostas literais de subdivisões substituem a seleção anterior nas páginas do perfil de Fócio | Override posterior ao consolidado estruturado |
| PG110, campanhas `_004` | Reexecução de um volume substitui seus artefatos nas campanhas de localização e auditoria lexical | Override por volume; regra está no código |
| Regiões antes ausentes | Lista fixa dos 39 volumes escolhidos naquela etapa; PO003 posteriormente atualiza itens sem destino | Seleção dependente da ordem histórica |
| Sete volumes com seções internas | Quatro planos com limites, famílias e âncoras literais | Extração do OCR reproduzida em duas execuções |

## Onde estão os detalhes que não devem se perder

Em `fixtures/index_rebuild/historical_assertions/` já estavam preservados:

- Perfis PG069, PL010, PG110 e PO022, incluindo avisos editoriais, citações,
  limites e âncoras.
- Duas decisões de continuidade de PG046, com spans, texto, imagem e proveniência.
- Registro de problemas das fontes e quatro ocorrências de reparo visual.

Em `fixtures/index_rebuild/overrides/` foram acrescentados:

- `pg046_pl217_selected_pages.json`: seleção original das 23 versões.
- `pg046_pl217_recovery_input.json`: insumos da recuperação, incluindo bancos/run IDs.
- `pg046_visual_fragment_links.json`: decisões visuais de fragmentos.
- `pg046_numeric_proposals_not_applied.json`: as duas propostas numéricas, conservando
  explicitamente `visual_reading_proposal_not_applied`, revisor e versões OCR.
- `source_repair_visual_review.json`: revisão original dos reparos visuais; completa
  a exportação `historical_assertions/documents.jsonl`.
- `pg110_survey_override.json` e `pg110_lexical_override.json`: baseline, override,
  volume substituído e configuração da reexecução. Não copiam os 407 resultados.
- `regional_volume_selection.json`: seleção de volumes aceita por
  `--selection-manifest`; não confundir com limites de regiões.
- `external_page_artifacts.json`: inventário dos artefatos de página referenciados
  pelas seleções, com hashes; esses artefatos não foram duplicados aqui.
- `preservation.json`: origem, tamanho, hash e indicação de cópia literal ou
  projeção de configuração para cada arquivo preservado nesta rodada.

As cópias literais conservam os caminhos históricos, inclusive absolutos. Isso é
proveniência, não portabilidade automática: ao mover o projeto, os consumidores
ainda podem exigir adaptação explícita de caminhos.

## Como reaplicar e em qual ordem

1. Aplicar a precedência dos parser runs da seleção congelada.
2. Reconstruir a consolidação estruturada, usando a seleção PG046/PL217 em
   `--override-selection` e as continuidades em `--assembly-reviews`. Essa etapa
   ainda requer campanha e artefatos indicados nos manifestos.
3. Executar o survey com os perfis delimitados em `--profile`. O perfil PG104 e
   suas propostas literais entram por `--literal-profile` e `--literal-proposals`;
   no código atual, substituem as páginas selecionadas anteriormente naquele escopo.
4. Se reproduzir a campanha incremental histórica, regenerar PG110 e substituí-lo
   na baseline com `merge_index_candidate_campaign.py`, tanto no survey quanto na
   auditoria lexical. Uma execução global nova com a regra corrigida deve ser
   comparada antes de ser considerada equivalente a essa composição antiga.
5. Consolidar reparos e relações na ordem documentada em
   [index_search_consolidation.md](index_search_consolidation.md). O override de
   relações após os reparos usa um catálogo intermediário, não o catálogo final.
6. Reaplicar a seleção regional preservada; adicionar o refresh PO003 apenas aos
   itens sem destino. Acrescentar os quatro planos internos conforme a receita.

Os comandos detalhados e as dependências estão em
[index_campaign_regeneration.md](index_campaign_regeneration.md) e no campo
`consumer`/`remaining_dependencies` do registro JSON. O registro não executa nem
aceita automaticamente uma proposta visual.

## Limites desta preservação

Salvar os overrides impede perder decisões que não podem ser redescobertas apenas
por regex. **Isso ainda não torna a cadeia inteira independente de `data/`.**
As seleções PG046/PL217 apontam para snapshots/execuções anteriores; PG104 exige
propostas derivadas; a seleção regional exige o inventário com limites e spans;
as revisões visuais apontam para imagens e leituras históricas.

Preserve o OCR, `ocr_versions.db`, `tesseract.db` e as dependências ainda necessárias
até sua reconstrução estar demonstrada. Os hashes documentais permitem conferir
se o material salvo é o mesmo; não são uma nova exigência de certificação para
apresentar candidatos de busca.

Para um override novo, registre: ID estável, escopo, comportamento substituído,
regra escolhida, evidência original, revisor, estado de aplicação, consumidor,
precedência e dependências. Diferencie sempre **aplicado**, **perfil delimitado**,
**proposta não aplicada** e **seleção histórica**.

## Novos mapas internos: PL167 e PG043

O plano [scoped_body_numbering.json](../../fixtures/scoped_body_numbering.json)
preserva os avisos editoriais, limites das obras e âncoras visuais para os
índices de Rupert em PL167 e Nono em PG043. O consumidor é
`scripts/recover_scoped_body_links.py`; o resultado foi incorporado ao catálogo
experimental como candidatos de arquivo, sem certificação do trecho.
São 4.295 registros antes sem destino que ganharam alternativas físicas.
O [relatório e a receita](../recuperacao/scoped_body_numbering_links.md) documentam fontes,
incertezas e reprodução. Guarde esse plano junto dos demais overrides.

## Diagnósticos de OCR e segmentação a preservar

As fixtures [bounded_lexical_case_reviews.json](../../fixtures/bounded_lexical_case_reviews.json)
e [index_ocr_reading_case_reviews.json](../../fixtures/index_ocr_reading_case_reviews.json)
registram as conferências visuais de PG043/PL167. Incluem três referências
numéricas lidas incorretamente em PL167/921, marcadores omitidos no corpo e uma
lista numérica incorporada ao lema pelo parser. São evidências/propostas,
**não correções aplicadas** ao OCR ou aos links consolidados.
A [auditoria lexical reproduzível](../recuperacao/bounded_index_lexical.md) mantém leituras e
faixas alternativas num banco próprio e não escolhe uma versão por votação.
