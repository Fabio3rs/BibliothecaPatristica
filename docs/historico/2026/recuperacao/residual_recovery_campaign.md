# Campanha de recuperação dos resíduos da auditoria

Execução de 2026-11-05, saída `data/index_entry_parser/residual_campaign_002/`.
Não executa inferência nem altera OCR, índices, resolvedores ou bancos de origem.
O novo `recovery.sqlite` usa WAL e contém tabelas de páginas, resíduos, unidades e
cláusulas. É staging literal, não importação canônica nem autorização de publicação.

## Base comparável e alcance

A população fixa é `conservation_audit_003`: páginas e envelopes regionais
inteiros, inclusive páginas que nunca geraram candidatos. As fontes de verdade
para reprodutibilidade são os hashes e os snapshots daquela auditoria e de seu
parser, não a qualidade editorial presumida dos registros.

Das 480 páginas selecionadas, 479 foram avaliadas, em 48 volumes/partes.
PG046/637 foi excluída porque o OCR mudou após a auditoria (correção humana de
`optima`). Ela permanece nos resultados com `source_changed`; não foi ignorada
silenciosamente nem comparada usando spans antigos sobre texto novo.

Esta campanha **não consolida todas as reextrações locais posteriores**. Em
particular, os ganhos de PG046/PL217 são relativos à base histórica da auditoria,
e não devem ser somados à recuperação local já relatada. O novo overlay também
não substitui revisões visuais existentes. A consolidação futura deve escolher
explicitamente uma versão por ocorrência de origem.

## O achado que muda a prioridade

| Origem do resíduo | Caracteres não brancos | Novos caracteres estruturados candidatos |
|---|---:|---:|
| Página sem resultado do parser na execução original | 1.240.803 | 143.929 |
| Perfil genérico executado | 279.814 | 6.880 |
| Perfil PO executado | 33 | 0 |
| Total comparável | 1.520.650 | 150.809 |

**81,6%** do resíduo dessa base vem de páginas sem resultado do parser. A falta de
execução na população expandida é um problema distinto de uma gramática incapaz
de reconhecer o texto. A auditoria inclui páginas adicionais dentro das regiões,
enquanto a campanha original do parser selecionava um subconjunto de páginas.
Não se deve interpretar todo resíduo como rejeição pelo parser.

## Classificação e gramática aplicada

O classificador usa o conteúdo integral dos spans, nunca o snippet truncado dos
relatórios. Os runs de cobertura podem atravessar tags e blocos XML: são
intersectados com os corpos dos blocos antes da análise. A soma dos caracteres
dos fragmentos deve reproduzir exatamente o resíduo da auditoria.

Cada fragmento conserva sinais múltiplos e recebe uma família primária para o
ranking sem dupla contagem. As classificações são hipóteses sintáticas, não
causas comprovadas. O ranking também é agrupado por volume, coleção e perfil.

| Família primária | Caracteres residuais | Novos caracteres estruturados candidatos |
|---|---:|---:|
| Namespace romano seguido de localizador arábico | 484.979 | 144.999 |
| Texto numérico não classificado | 314.439 | 5.235 |
| Dependência impressa como `ibid.` | 245.414 | 520 |
| Subdivisões minúsculas | 140.618 | 0 |
| Hifenização entre linhas | 98.394 | 0 |
| Fragmento aberto com hífen | 85.698 | 0 |
| Localizador explícito `vers.` | 66.304 | 0 |
| Localizadores apenas romanos | 61.824 | 55 |

Tabela parcial; todas as famílias estão em `family_ranking.csv`. A família
primária descreve um fragmento que pode conter formatos mistos. Recuperação
dentro de um fragmento não significa aprovação do fragmento inteiro.

Foi reutilizada `entry_parser_literal_rows.attributed_reference_groups` para
parágrafos **do OCR**, com seleção por assinatura, sem lista fixa de volumes:

- Envelope candidato de índice, sem cruzamento de fronteira ou bloco.
- Parágrafo integralmente residual, sem consumir entradas anteriores.
- Assinatura repetida de romano + arábico na região e presente no parágrafo.
- Proprietário textual, referências literais completas e ausência de cauda.
- Todos os algarismos do parágrafo dentro dos grupos de referências.
- Rejeição de contextos mistos `vers.`, `cap.`, `lib.`, namespace deixado no
  proprietário e inicial A–D ambígua após ponto/ponto e vírgula.

Essas condições reduzem o risco, mas **não provam limites de verbete**. O registro
é `paragraph_with_literal_clauses`; não se transforma cada parágrafo ou cláusula
em lema independente. Tomos, edição, unidade de paginação, contexto e destinos
não são inferidos. `ibid.` permanece dependência pendente.

O caso PG122/770 `ibid., 17. A Phoca devictus...` revelou uma falha de
generalização: a gramática original pode absorver a preposição `A` como letra de
subdivisão. A campanha agora se abstém nesses casos. Também rejeita proprietários
terminados em romano quando o token pode pertencer ao localizador seguinte.
Esses dois filtros rejeitaram 69 parágrafos da primeira execução exploratória.
Por isso **`residual_campaign_001` foi substituída por `_002`** para avaliação.

## Resultado mecânico

| Medida | Resultado |
|---|---:|
| Fragmentos residuais classificados | 1.954 |
| Unidades textuais propostas | 858 |
| Cláusulas/grupos literais propostos | 4.016 |
| Caracteres residuais antes | 1.520.650 |
| Caracteres residuais depois | 1.369.841 |
| Ganho de estruturação candidata | 150.809 (9,9%) |
| Ganho fora de PG046/PL217 | 114.270 caracteres |
| Tokens arábicos adicionais em grupos de referências | 4.182 |
| Tokens numéricos lexicais adicionais, incluindo romanos | 7.949 |
| Hipóteses de passagens repetidas entre blocos | 7 |
| Propostas atingidas por alerta de repetição | 1 |
| Violações mecânicas dos invariantes | 0 |

Tokens não equivalem a referências materiais: podem ser tomos, elementos de
listas, extremos de intervalo; a regex antiga de romanos também reconhece `C`
ou `D` de subdivisão. A métrica de tokens arábicos foi separada por esse motivo.

Os maiores ganhos por volume foram PL003 (76.840 caracteres), PL217 (29.659),
PL101 (16.550) e PG122 (13.556). As unidades antigas permanecem intactas. A
contabilização antes/depois proíbe perdas numéricas anteriores, consumo duplicado,
mudança de categorias externas à recuperação e aumento artificial de cobertura.
Isso não mede precisão editorial, recall visual ou ausência de regressões
semânticas; esses indicadores continuam não medidos.

## Anomalias e fidelidade do OCR

Foram agrupados 9.942 candidatos com alertas, dos quais 9.370 pertencem à fila
regional de interesse. A diferença para 9.390 é a exclusão dos vinte registros
afetados pela fonte alterada em PG046/637. Os padrões são mutuamente agrupados
por combinação de sinais, não somados por alerta individual.

O maior padrão isolado contém 3.766 candidatos com apenas tokens romanos antes
da referência, sem outro alerta. Outros 2.403 combinam esse sinal com continuação
sem proprietário. Isso **não autoriza declarar essas entradas erradas**: letras
isoladas, nomes com romanos e abreviações requerem contexto. A fila conserva os
spans, evidências e estados anteriores sem resolver automaticamente os alertas.

O detector de repetição procura janelas idênticas de 16 palavras (pelo menos
80 caracteres) em blocos principais diferentes. Preserva ambas as ocorrências,
seus hashes e spans, sem deduplicação automática: repetição também pode ser
legítima no impresso. Detectou o trecho duplicado de PL003/821, confirmado na
revisão visual, além de seis hipóteses em outras páginas.

## Conferência visual dirigida

Relatórios:

- `data/index_entry_parser/residual_visual_review_001/visual_families_pl003_pl101.md`.
- `data/index_entry_parser/residual_visual_review_001/visual_pg122_773_seed73.md`.

PL003 declara tomo/coluna/subdivisão; PL101 declara tomo/página da edição
Frobenius. O significado de `vers.` foi confirmado como verso poético na cadeia
examinada de PL101. Essas evidências estão registradas, mas não foram convertidas
em um mapa global de destinos.

Cinco propostas sorteadas em PG122/773 apresentaram sete associações
cláusula→referência coerentes visualmente. A escolha é dirigida a propostas e
não mede recall da página ou precisão global. Na mesma página, fora da seleção,
foram observadas onze entradas ausentes do OCR, uma continuação órfã e uma fusão
de entradas. PL101/728 também omite uma entrada; PL003/821 duplica texto. O
processamento do OCR sozinho não consegue reconstruir com fidelidade essas
ausências. A próxima etapa deve confrontar essas páginas com OCR alternativo,
preservando a evidência da mesma imagem.

## Executar e consultar

```bash
python scripts/recover_audited_index_residuals.py \
  --audit data/index_entry_parser/conservation_audit_003 \
  --workers 20 --seed 73 \
  --out data/index_entry_parser/residual_campaign_proxima
```

Usar diretório novo. A CLI abre os SQLite de entrada com `mode=ro` e
`query_only=ON`; não abre nem escreve no banco principal de índices. `manifest.json`
registra execução de origem, hashes dos artefatos, código e parâmetros.

Artefatos: `summary.json`, `report.md`, rankings CSV, `residual_queue.jsonl`,
`anomaly_queue.jsonl`, `proposals.jsonl`, `page_comparison.jsonl`,
`section_comparison.json`, `repeated_passages.jsonl`, `review_sample.json` e
`recovery.sqlite`. A amostra seed 73 é estratificada por coleção/família; não
contém veredictos nem constitui ground truth independente.

```sql
SELECT p.source, c.owner_raw, c.reference_raw
FROM clauses c JOIN units u ON u.id = c.unit_id
JOIN pages p ON p.source = u.source;
```

142 testes locais passaram, incluindo novos casos negativos, invariantes de
conservação, fonte alterada, segmentação/continuidade, staging relacional e
preservação byte a byte dos bancos de entrada na fixture. O SQLite produzido
passou `quick_check` e `foreign_key_check`.

## Próximos alvos

1. Cobrir páginas ainda sem extração, selecionando gramáticas por assinatura e
   confrontando resultados com regiões completas; não interpretar isso como
   simples relaxamento das validações.
2. Especializar cláusulas com contexto elíptico/`ibid.` e as subdivisões
   minúsculas, com negativos e estados de contexto separados.
3. Recuperar omissões e duplicações comprovadas em OCR alternativo. Não tratar
   as sete hipóteses de repetição como sete erros já demonstrados.
4. Consolidar overlays por origem, incluindo as correções locais de PG046/PL217.
5. Revisar a amostra do diff regional existente; esta campanha mede conservação
   nos envelopes da auditoria, sem certificar que as fronteiras são completas.

## Registro persistente dos problemas da fonte

`data/index_entry_parser/profiles/source_quality_issues_v1.json` registra oito
problemas visuais dirigidos em três páginas, separados da execução do parser:

| Página física | Problemas registrados |
|---|---|
| PG122/773 | Onze inícios omitidos, continuação órfã de Dalassenus, fusão Dalmatarum/Dalmatius e perda de `sqq.` |
| PL101/728 | Entrada Æthiopia omitida e duplicação de `428` |
| PL003/821 | Passagem duplicada na transição de colunas e material marginal inexistente no impresso |

As duas primeiras têm `source_completeness=known_omission`. PL003/821 tem defeitos
de transcrição, mas sua completude não foi estabelecida. Nenhuma página foi
certificada integralmente, nenhum problema foi reparado automaticamente e não
se extrapola a taxa de omissão para o corpus.

Cada registro preserva caminho e SHA-256 do OCR, fac-símile e relatório de revisão,
localização visual descritiva, autoria da revisão e recuperação pendente.
Não se inventam spans para trechos que não existem no OCR. Mudança em qualquer
evidência gera `stale_requires_recheck`, nunca resolução automática. A revisão
registrada foi feita pelo assistente, não é revisão humana.

```bash
python scripts/audit_index_source_issues.py \
  --out data/index_entry_parser/source_quality_issues_proxima
```

A execução `source_quality_issues_001` confirmou hashes atuais nas três páginas.
A CLI de recuperação carrega esse registro por padrão, com possibilidade de
escolher outro via `--source-issues`. Os alertas acompanham a página e as novas
propostas mesmo quando a extração mecânica tem sucesso. Ausência no registro
significa `not_listed_not_certified`, não fonte completa. A execução histórica
`residual_campaign_002` permanece intacta; os alertas estão no registro separado
e serão incorporados às próximas execuções.

## Recuperação pesquisável a partir do histórico OCR — 2026-11-06

O novo modo `--versions-db` de `scripts/propose_index_source_recovery.py` lê
diretamente `ocr_versions.db` com `mode=ro` e `query_only`. Usa o registro de
problemas como escopo; não percorre o corpus inteiro. A implementação está em
`tools/indexing/historical_source_candidates.py`. O modo antigo `--variant-audit`
continua disponível, com seu contrato anterior de snapshots da mesma imagem.

### Método

1. Lê o arquivo atual novamente, mesmo que tenha mudado desde a revisão registrada.
   A mudança fica sinalizada; nenhum span de uma revisão antiga é transferido.
2. Consulta todas as versões da página e preserva snapshots, modelo, engine,
   ID, hashes armazenados e calculados. Hash diferente da imagem não impede busca.
   Reutiliza `history_page_identity`: PL020/612–1223 é material removido do volume;
   substituições históricas conhecidas ficam sinalizadas, sem declarar identidade
   visual apenas por cadastro de volume/página.
3. Mascara XML, atributos, cabeçalhos e comentários do modelo, mantendo offsets
   brutos. Texto sem estrutura pode ser pesquisado; XML desconhecido não é
   presumido como texto limpo. Fonte atual não pesquisável não conta como omissão
   demonstrada de uma âncora.
4. Procura as âncoras registradas com normalização de acentos, ligaduras e
   hifenização. Usa a gramática analítica existente para delimitar proprietário e
   referência literal. Números não são corrigidos por normalização ou votação.
5. Alinha tokens entre versões. Pequenas coincidências acidentais, como `I, 1`,
   não fragmentam uma lacuna em dezenas de diferenças. A expansão para cláusulas
   vizinhas exige flancos textuais de pelo menos quatro tokens, únicos em ambas
   as leituras. Mesmo assim, são candidatos: uma diferença pode representar
   grafia ou segmentação divergente, e não omissão.
6. Preserva cláusulas adjacentes como contexto, sem atribuí-las automaticamente
   ao mesmo verbete ou resolver `ibid.`. Sinaliza proprietário numérico, múltiplos
   parágrafos, continuação provável e localizador interrompido. A preposição em
   `634. A magis...` não é incorporada como subdivisão A da referência anterior.
7. Registra menor quantidade de ocorrências numa alternativa como evidência de
   duplicação possível. Nenhuma ocorrência do OCR atual é apagada.

### Resultado do piloto

Execução vigente: `data/index_entry_parser/historical_source_candidates_003/`.
As execuções `_001` e `_002` são intermediárias de desenvolvimento.

| Medida | Resultado |
| --- | ---: |
| Páginas examinadas | 3 |
| Versões encontradas | 17 |
| Versões alternativas comparadas | 14 |
| Versões idênticas ao arquivo atual | 3 |
| Versões com imagem de hash diferente, mantidas pesquisáveis | 2 |
| Fragmentos estruturados por versão | 84 |
| Evidências de duplicação por versão | 6 |

Os 84 fragmentos incluem interpretações alternativas e trechos repetidos entre
versões: **não são 84 novos verbetes**. PG122/773 responde por 76 linhas e PL101/728
por oito. PL003/821 responde pelas seis evidências da mesma passagem duplicada.
As duas versões de hash diferente são 140651 (PG122/773) e 239592 (PL101/728).

Quatro formas de nome ausentes na busca normalizada do corpo atual ganharam
fragmentos com referências: **Dacibyza, Dadamus, Dalassenus e Æthiopia**. Cada uma
tem três leituras alternativas pesquisáveis. Isso não significa três confirmações
independentes. Por exemplo, os números de Dadamus divergem entre leituras; as
alternativas ficam preservadas. `Æthiopia quid significat in Scriptura, I, 766`
está nas versões 423683, 544540 e 1029694. A expansão também recupera material
vizinho como Dadastana e Dagisthense, ainda com variantes OCR.

A consulta `nec dare potuerunt` encontra as seis evidências de PL003: uma ocorrência
em cada alternativa contra duas no atual. A revisão visual anterior já registrava
a duplicação; esta execução mede a evidência textual, sem renovar certificação.

Foram **78 testes** na suíte focada, incluindo preservação dos bancos/fontes,
busca por ligadura, spans, markup, lacunas delimitadas, não expansão sem contexto,
referências divergentes, duplicações e exceções de identidade física.

### Repetir e pesquisar

```bash
python scripts/propose_index_source_recovery.py \
  --versions-db data/ocr_versions.db \
  --registry data/index_entry_parser/profiles/source_quality_issues_v1.json \
  --out data/index_entry_parser/historical_source_candidates_next

python scripts/propose_index_source_recovery.py \
  --search-db data/index_entry_parser/historical_source_candidates_003/candidates.sqlite \
  --query 'Æthiopia' --limit 10
```

`--volume PG122` pode restringir a recuperação; é repetível. O diretório de saída
precisa ser novo. A busca abre somente o SQLite experimental em modo leitura.

O banco usa WAL e FTS5. Tabelas `pages`, `readings` e `proposals` preservam a
proveniência e os estados separados de segmentação, atribuição, edição e destino;
`version_id` liga a proposta à leitura/modelo e ao snapshot. `data_json` conserva
spans, citações, flancos e contexto. Há também exportação JSONL, resumo e manifesto
com hashes de código/dependências. Não houve chamada de inferência, atualização
de OCR, banco canônico ou catálogo global. Os 62.075 itens sem destino do balanço
anterior não mudam com esta recuperação de fontes.

Próximo aproveitamento: reconciliar estes fragmentos por ocorrência com a extração
selecionada e consultar os mapas editoriais para as referências recuperadas.
Não promover uma variante numérica a correção permanente apenas porque ela produz
um destino; as variantes já podem ser pesquisadas no banco experimental.

## Reconciliação pesquisável do histórico — 2026-11-06

Implementação: `tools/indexing/historical_source_reconciliation.py`, com CLI em
`scripts/reconcile_index_source_candidates.py`. Resultado vigente:
`data/index_catalog/historical_source_reconciled_002/`. A execução `_001` é
intermediária e não deve ser somada à vigente.

A comparação usa os 377 registros do catálogo nas três páginas de origem.
Alinha ocorrências por spans dos snapshots e contexto textual delimitado;
semelhança de nome, sozinha, produz uma possível correspondência. Referências
divergentes continuam separadas, inclusive listas versus intervalos. Ocorrências
repetidas na mesma leitura não são fundidas por igualdade de nome e referência.
Os offsets históricos e os da transcrição visual mantêm espaços de coordenadas
distintos do OCR atual.

Também reutiliza as quatro ocorrências de
`data/index_entry_parser/source_repair_staging_002/documents.jsonl`, conferidas
visualmente em uma rodada anterior pelo assistente. Não são quatro novas
descobertas nem uma revisão humana. Os vínculos com leituras históricas usam
versão, snapshot e intervalo de referência, preservando alternativas numéricas.

| Medida | Resultado |
| --- | ---: |
| Fragmentos históricos contabilizados exatamente uma vez | 84 |
| Interpretações pesquisáveis no suplemento | 60 |
| PG122 / PL101 | 54 / 6 |
| Sem correspondência encontrada no catálogo | 55 |
| Possíveis correspondências | 4 |
| Correspondência com referência divergente | 1 |
| Ocorrências de revisão anterior, incluídas nas 60 | 4 |
| Caso de duplicação em PL003 / registros existentes sinalizados | 1 / 2 |
| Novos destinos físicos | 0 |

**60 interpretações não equivalem a 60 verbetes impressos únicos.** Permanecem
variantes de nome e de referência que podem representar a mesma ocorrência.
As seis evidências de duplicação de PL003 viraram uma anotação ligada aos dois
registros existentes; nenhum foi apagado. `validation.json` registra a conservação
das propostas e seis consultas de exemplo, incluindo Dacibyza, Dadamus,
Dalassenus, Æthiopia, Dadoa e Dagon.

Os inventários `profiles.json` consultados na campanha `global_targets_20261106_004`
estão vazios para estes volumes. Isso significa ausência de mapa específico nesse
inventário, não demonstra inexistência de evidência no corpus. PL101 cita a edição
Frobenius, conforme `residual_visual_review_001/visual_families_pl003_pl101.md`;
não se substitui essa paginação por colunas Migne. Os links disponíveis no
suplemento levam ao **índice de origem**, explicitamente distintos de destinos.
Os 62.075 itens sem destino do balanço anterior não diminuem nesta rodada.

### Reproduzir e consultar junto ao catálogo

```bash
python scripts/reconcile_index_source_candidates.py \
  --recovery data/index_entry_parser/historical_source_candidates_003 \
  --catalog data/index_catalog/search_candidates_002/search.sqlite \
  --reviewed data/index_entry_parser/source_repair_staging_002/documents.jsonl \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --out data/index_catalog/historical_source_reconciled_next

python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --supplement-db data/index_catalog/historical_source_reconciled_002/search.sqlite \
  --query 'Æthiopia quid significat'
```

A saída precisa ser um diretório novo. O suplemento usa SQLite WAL e FTS5, com
proveniência, alternativas, estados e anotações. `--supplement-db` é repetível e
compatível com os overlays `--relations-db` existentes. A busca combina posições
dos resultados por reciprocal rank; esse score ordena resultados, não certifica
atribuição nem destino. Correspondências aproximadas não transferem destinos.
O suplemento registra o catálogo de origem e a CLI rejeita seu uso com outro
catálogo. Os manifestos registram hashes das fontes, do código e dos registros
comparados; hashes de imagem diferentes não são uma regra de exclusão.

Validação: **45 testes passaram** nas suítes de reconciliação, recuperação
histórica, busca, relações editoriais e diff de destinos. Entradas e bancos de
origem foram acessados somente para leitura. Nenhum OCR ou banco canônico foi
modificado; não houve inferência. Para OCR corrigido, regenere primeiro a
recuperação histórica e depois a reconciliação em novos diretórios.
