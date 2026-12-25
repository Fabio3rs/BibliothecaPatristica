# Política de recuperação e navegação dos índices

O produto é um buscador de textos históricos com OCR imperfeito. A unidade de
entrega é um resultado útil com caminhos de navegação, não um certificado individual.
Essa política distingue disponibilidade para busca de autorização para modificar
dados canônicos. Não muda os contratos de importação ou reparo permanente.

## Disponibilidade e evidência

- Entradas, cláusulas e grupos com notação pendente podem ser pesquisados pelo texto
  disponível. O leitor pode abrir a fonte do índice mesmo sem destino localizado.
- Destinos numéricos, aproximados ou ambíguos podem ser apresentados. Falta de
  confirmação lexical, namespace definitivo ou validação visual não é veto.
- Preservar todas as alternativas. Top K limita a apresentação, não elimina dados.
- Destacar paginação documentada, correspondência integral/parcial, aproximação OCR
  e fontes históricas. Pontuações heurísticas não são probabilidades de acerto.
- Arquivo ausente recebe sinalização e não é anunciado como link navegável; o registro
  permanece pesquisável. Fonte alterada não autoriza transferir spans antigos para o
  texto atual, mas continua sendo evidência identificada por versão.
- `verified=false` e `import_ready=false` dizem respeito à certificação/importação;
  **não devem ser usados como filtros de exclusão do buscador de candidatos**.
- Correção do OCR, troca de associação canônica e descarte permanente de alternativas
  continuam sujeitos aos contratos e à verificação próprios dessas operações.

Não abrir nova investigação como requisito para exibir um candidato já útil.
Ordenar o trabalho posterior por ganho de recuperação, ranking e cobertura medidos.

## Implementação sobre os artefatos existentes

`scripts/index_candidate_search.py` reutiliza `audit.sqlite` da campanha lexical
e `survey.sqlite` do levantamento global, ambos somente leitura. Não reexecuta OCR,
mapas editoriais, embeddings ou inferência. Escreve `search.sqlite` com WAL e FTS5
`unicode61`, normalização compartilhada de grego/latim e uma CLI de consulta.

Há uma linha pesquisável por ocorrência auditada; grupos sem ocorrência interpretada
ganham uma linha própria. Portanto, a contagem de itens pesquisáveis não é a contagem
de verbetes impressos. Os IDs de grupo permitem agrupar itens numa interface futura.
Grupos das fontes substituídas pelo catálogo PO015 não são duplicados. Unidades sem
nenhum grupo de referência não pertencem aos inputs desta exportação; continuam nos
experimentos de extração e não são contabilizadas como já exportadas.

Tabelas:

- `items`: texto literal, volume, fonte, referência, estado e proveniência;
- `items_fts`: índice textual normalizado;
- `candidates`: todas as páginas alternativas, ranking, motivos, snippets e evidências
  atuais/históricas, incluindo modelo, versão e spans quando disponíveis;
- `metadata`: versão da política, código, inputs, contagens e cobertura.

O `metadata_json` distingue `searchable` de `canonical_write_allowed=false`.
`with_destinations` significa pelo menos um arquivo existente; `source_only`
significa registro pesquisável sem destino navegável nesta exportação. O caminho da
fonte é preservado, mas sua disponibilidade no host consumidor deve ser verificada.

Ranking inicial dos destinos, independente da relevância textual FTS da consulta:

| Evidência | Pontos |
|---|---:|
| Paginação de perfil documentado/catálogo PO015 | 40 |
| Candidato numérico sem namespace confirmado | 10 |
| Rótulo completo exato / normalizado / fuzzy | 60 / 55 / 40 |
| Somente primeiro token exato / normalizado / fuzzy | 10 / 8 / 4 |

Soma paginação ao melhor apoio lexical, sem votação por quantidade de versões OCR.
Histórico de fonte substituída ainda não identificado reduz à metade seu apoio
lexical, sem excluir o candidato. Arquivos existentes precedem arquivos indisponíveis.
Empates são estáveis por caminho. Não há corte mínimo de score. Os pesos são uma
baseline explícita, ainda não calibrada em amostra representativa.

## Comandos

```bash
python scripts/index_candidate_search.py build \
  --audit data/index_catalog/global_lexical_versions_002/audit.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_002/survey.sqlite \
  --out data/index_catalog/search_candidates_001

python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_001/search.sqlite \
  --query 'Ἰώβ' --limit 5 --candidate-limit 20

python scripts/index_candidate_search.py evaluate \
  --db data/index_catalog/search_candidates_001/search.sqlite \
  --reviews docs/data/po015_lexical_visual_review_v1.json \
  --out data/index_catalog/search_candidates_001/review_metrics.json
```

Para repetir a construção, escolher um novo diretório. Nenhum dado anterior é
sobrescrito. O catálogo é consultável localmente e pode alimentar uma interface;
esta entrega não publica mudanças no site.

## Avaliação e denominadores

Medir Recall@1/5/10/20, Precision@1/5/10/20, MRR e cobertura. Separar cobertura de
extração, proporção de itens com destino e recuperação dos positivos revisados.
Não converter a quantidade de candidatos em quantidade de acertos certificados.

O comando `evaluate` mede o ranking de arquivos para referências revisadas, não a
relevância ponta a ponta da busca FTS para uma consulta livre. Aceita a amostra visual
PO015 existente, incluindo os falsos negativos lexicais cujo destino foi visto no
fac-símile. É revisão visual anterior pelo assistente, amostra de desenvolvimento;
não é avaliação humana independente nem estimativa global de qualidade.

Também aceita JSON `{"samples": [...]}` com registros:

```json
{
  "id": "ID_DA_OCORRENCIA_EXISTENTE",
  "reviewed": true,
  "reviewer": "identificação do revisor",
  "sampling": "descrição da seleção",
  "human_reviewed": true,
  "positive_files": ["caminho real conferido"],
  "negative_files": [],
  "gold_complete": false
}
```

Todos os positivos são preservados, inclusive páginas não recuperadas. IDs ausentes
do catálogo contam como falha de recuperação. Consultas não revisadas ficam fora das
métricas, com lista explícita, mas permanecem disponíveis para busca.

- Recall@K: fração dos positivos revisados presentes no top K, macro média por consulta.
- MRR: inverso do primeiro rank positivo, zero quando não recuperado.
- Precision@K: positivos/K; posições não preenchidas contam como zero. Se houver
  páginas retornadas não julgadas e `gold_complete=false`, fica `null`, com denominador
  explícito. Não classificar páginas não julgadas automaticamente como erradas.
- JudgmentCoverage@K: proporção dos retornados com julgamento disponível.
- `candidate_coverage`: positivos revisados presentes entre todas as alternativas.

Com julgamentos incompletos, Recall mede somente positivos conhecidos. Novas amostras
podem melhorar a estimativa sem bloquear os resultados pesquisáveis já disponíveis.
Sem amostra revisada, métricas ficam indisponíveis, e a exportação continua utilizável.

## Execução inicial sobre a campanha global v2

Artefatos: `data/index_catalog/search_candidates_001/`.

| Medida | Total |
|---|---:|
| Itens pesquisáveis | 317.740 |
| Grupos de referência distintos representados | 273.103 |
| Volumes com itens | 227 |
| Ocorrências provenientes da auditoria lexical | 239.995 |
| Grupos adicionais sem ocorrência interpretada | 77.745 |
| Itens com ao menos um destino navegável | 154.668 |
| Itens sem destino, pesquisáveis pelo índice | 163.072 |
| Links candidatos navegáveis, preservando alternativas | 196.519 |
| Itens com múltiplos candidatos | 16.401 |
| Itens com destinos, sem apoio lexical em nenhum deles | 116.789 |

Cobertura de destino: 48,68% dos itens exportados, ou 64,45% das ocorrências da
camada lexical. Denominadores diferentes: grupos ainda não interpretados passaram
agora a integrar a população pesquisável, sem serem apresentados como destinos
resolvidos. Os 317.740 itens também não são 317.740 verbetes únicos.

A amostra visual anterior de PO015 contém oito consultas, todas com um único
arquivo candidato. Recall@1/5/10/20, Precision@1, MRR e cobertura dos positivos
foram 1,0. Pelo denominador fixo K, Precision@5/10/20 foi 0,2/0,1/0,05: há somente
um arquivo retornado por consulta. Isso verifica a preservação dos destinos nessa
amostra pequena; não demonstra qualidade global nem discriminação entre muitos
candidatos. Os dois falsos negativos lexicais também continuam navegáveis.

A busca real `Ἰώβ` retornou três referências de PO015 com arquivos físicos 204,
233 e 235; saída em `search_example_job.json`. A revisão armazenada confirma o
par referente a 204; a consulta não transforma os demais em pares certificados.

82 testes passaram, incluindo candidatos apenas numéricos, ambiguidades, fontes
alteradas, preservação de versões, grupos pendentes, normalização grega, positivos
múltiplos, consultas ausentes e julgamentos incompletos. Nenhuma inferência ou
atualização canônica foi executada.

## Diagnóstico dos itens sem destino

Comando reproduzível, somente leitura:

```bash
python scripts/index_candidate_search.py diagnose \
  --db data/index_catalog/search_candidates_001/search.sqlite \
  --out data/index_catalog/search_candidates_001/destination_gaps.json
```

Na execução inicial, os 163.072 itens `source_only` dividem-se em:

| Etapa de origem | Itens |
|---|---:|
| Ocorrência registrada sem arquivo candidato | 85.327 |
| Localização não tentada devido a flags de segmentação/notação | 72.045 |
| Notação pendente (genérica ou perfil especializado) | 3.887 |
| Fonte/span inválido na execução anterior | 1.811 |
| Continuidade lógica adiada | 2 |

Não é filtro lexical: 116.102 itens `no_lexical_match` e 687 `target_incomplete`
continuam com arquivos navegáveis. No levantamento anterior, o ramo
`segmentation_or_notation_review` ocorre antes de `numeric_screen`, impedindo a
consulta aos mapas; isso é comportamento legado, não regra do novo catálogo.

47.254 dos 72.045 grupos bloqueados contêm sintaticamente listas numéricas simples.
Essa é uma oportunidade de geração de candidatos com flags preservadas, sem exigir
certificação; não prova que cada número seja página nem que haverá correspondência.
Entre as 85.327 ocorrências sem candidato, 83.449 não encontraram coincidência de
cabeçalho com suporte de sequência. As demais incluem 1.582 fronteiras ausentes,
140 namespaces não mapeados, 63 marcadores PO015 ausentes e 51 casos de marcadores
ambíguos, além dos demais motivos discriminados no JSON. Os 51 ambíguos merecem
preservação das alternativas quando a camada numérica for reexecutada.

O JSON contém contagens, combinações de causa e exemplos com caminhos/spans, sem
reprocessar o corpus nem alterar os candidatos. As flags são sobrepostas; não somar
suas contagens como se fossem registros independentes. O próximo ganho prioritário
é disponibilizar a saída numérica aproximada que o levantamento anterior não gerou,
antes de recorrer a embeddings ou verificação semântica desses casos.
