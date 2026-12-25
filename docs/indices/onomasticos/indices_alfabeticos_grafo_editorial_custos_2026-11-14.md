# Índices alfabéticos: base editorial, grafo e custo de tradução

Estado em 14 de novembro de 2026. Este documento reúne achados de leitura do catálogo SQLite, dos índices de obras já publicados, dos scripts de tradução e dos contratos de grafo. **Medição**, **observação anterior** e **hipótese** são distinguidas abaixo. Nenhuma mudança de produção ou de `web/` foi feita nesta análise.

## 1. Fontes e escopo

- Catálogo alfabético autorizado: [`search.sqlite`](../../../data/index_catalog/unified_onomastic_catalog_20261110/search.sqlite) e [`catalog_summary.json`](../../../data/index_catalog/unified_onomastic_catalog_20261110/catalog_summary.json).
- Traduções dos índices de obras: [`patristic_indices.db`](../../../data/patristic_indices.db), [exportador](../../../tools/export_indices_from_db.py) e `web/public/indices/*.json.gz`.
- Traduções do extrator alfabético anterior: [`alphabetical_indices.db`](../../../data/alphabetical_indices.db), [schema](../../../scripts/alphabetical_index_db.py) e [executor](../../../scripts/run_alphabetical_index_extraction.py).
- Referências arquiteturais: [frontend dos índices](../../propostas/frontend_indices_alfabeticos.md), [contrato kg-navigation-v1](../../knowledge_graph/kg_navigation_v1.md) e [estado do grafo](../../knowledge_graph/estado_e_resultados_2026-11-01.md).
- Triagem semântica anterior: `Augustinus`, `Altare`, `Christus`. Os escores KNN registrados naquela triagem são exemplos exploratórios; esta leitura não repetiu nem ampliou a amostragem estratificada.

## 2. Estado medido do catálogo

| Métrica | Valor |
| --- | ---: |
| Volumes com índices integrados | 272 |
| Verbetes | 344.276 |
| Rótulos literais distintos | 331.068 |
| Caracteres nos rótulos distintos | 13.223.029 |
| Comprimento médio / mediana / p90 / p99 | 39,94 / 33 / 71 / 151 caracteres |
| Verbetes com pelo menos um destino físico | 343.696 (99,8315%) |
| `source_only` | 580 (0,1685%) |
| Candidatos físicos armazenados | 794.717 |

Fonte: consultas somente leitura a `items`, `candidate_storage` e ao sumário citado acima. **Cobertura de destino não equivale a ocorrência literal certificada no OCR**: `state=with_destinations` informa que existe candidato navegável; a força da evidência deve ser obtida do candidato e da página, não inferida da porcentagem global. O JSON do candidato está comprimido em `candidate_storage.candidate_json`.

A taxonomia possui duas camadas. `index_category` representa o tipo/seção do índice editorial; `entity_type` é uma interpretação classificatória derivada. No sumário, `ONOMASTICA_HISTORICA` ocupa 268.303 dos 344.276 itens (77,93%). Por isso, esse `entity_type` isolado não resolve a fronteira entre pessoa, assunto, obra e enunciado. A seção impressa no volume e a página original do índice são a autoridade para a categoria editorial. O caso anteriormente auditado de `Joannes evangelista` em PL068 p. 567, na seção `INDEX AUCTORUM VETERUM`, ilustra a necessidade de capturar transições de seção dentro da página; este documento não refaz a inspeção do fac-símile.

## 3. Modelo editorial e unificação de termos

A unidade de evidência é a **ocorrência editorial**: rótulo como impresso, seção/categoria, volume, página original do índice, posição ou trecho da entrada, referência e destino. Não apagar nem substituir essa unidade ao agregar o grafo.

Proposta de níveis, ainda não implementada:

1. **Ocorrência** (`index_entry`): ID estável do item, texto original, volume, seção editorial, página-fonte e destinos.
2. **Nó lexical contextual**: reúne grafias idênticas ou variantes demonstradas para o mesmo sentido e categoria. Tem uma lista interna de ocorrências (`entry_ids`); preserva a contribuição de cada volume.
3. **Entidade/conceito global**: candidato a identidade entre nós lexicais de volumes, criado somente com evidência suficiente. Pode permanecer sem resolução.
4. **Aresta**: relação tipada e auditável entre ocorrências/nós; cada aresta guarda método e evidência.

Exemplo: `Joannes` em uma seção editorial de pessoas/autores pode compartilhar um nó com `João` se houver evidência de variante linguística e compatibilidade de identidade. Outro `Joannes` usado como livro, título ou assunto permanece em nó distinto. Mesmo `Joannes` na mesma categoria pode designar pessoas homônimas; **mesma grafia + mesma categoria é condição de candidatura, não prova de identidade**. Volume, obra, epíteto, cargo, cronologia, referência e página do índice podem sustentar ou impedir a unificação. O tipo editorial é mantido mesmo quando uma tradução ou inferência moderna preferir outro tipo.

Para a interface, um nó com N entradas internas deve listar as ocorrências e seus volumes, permitir abrir a página do índice e o destino, e expor quando a união é `exact_label`, `editorial_cross_reference`, `attested_variant` ou apenas `proposed_similarity`. O usuário deve poder voltar da agregação ao verbete impresso.

## 4. KNN e arestas: observações e hipóteses

A triagem anterior registrou `Augustinus` ↔ `Augustino` com similaridade 0,9584, `Altare` ↔ `Altarium` com 0,9426 e `Altare` ↔ `Altare Dei` com 0,9033. Também encontrou `Augustinus (Antonius)` próximo de `Augustinus` (0,8340), `Altare est Christus` próximo de `Altare` (0,8626) e fragmentos como `Christus, in` próximos de `Christus` (0,9659). Esses pares mostram por que um escore isolado não deve virar equivalência.

| Relação candidata | Sinais úteis | Publicação inicial |
| --- | --- | --- |
| Variante morfológica/ortográfica | lema ou radical compatível, mesma categoria editorial, contexto convergente | Aresta `variant_of`, após validação |
| Subentrada | vírgula, recuo, preposição final, continuidade no índice impresso, pai/filho do JSON de origem | Aresta `subentry_of` ancorada na página |
| Enunciado sobre termo | frase verbal, predicação (`Altare est Christus`), comprimento | Aresta `about`; nunca equivalência |
| Homônimo | epíteto, cargo, obra, volume, cronologia ou seção divergente | Nós distintos; `possible_homonym` opcional |
| Remissão explícita | `v.`, `vide`, `cf.` no impresso | Aresta `see`/`see_also` com citação |
| Proximidade vetorial | top-K e escore com filtros de categoria e volume | `similar_to` exploratória, separada das relações editoriais |

As regras acima são **hipóteses de tipagem para avaliação**, não um classificador validado em 30–50 rótulos. Para fragmentos, recuperar a estrutura pai/filho e a linha de origem antes de exportar um título público. Vizinhos KNN devem ser candidatos de navegação de 1–2 saltos, com limite de grau, não merges automáticos.

Os embeddings foram produzidos antes das últimas atualizações do catálogo. Uma reconciliação por ID e hash do texto deve medir cobertura e detectar vetores obsoletos antes de gerar top-K. A presença de um vetor não valida sua categoria nem a identidade do termo. Esta análise não certifica cobertura atual do banco vetorial de grande porte; `data/index_catalog/qwen_embeddings.sqlite` é outra base, com 24.718 registros `query`, e não deve ser confundida com a cobertura global anteriormente mencionada.

## 5. Proveniência e destinos na UI

Para cada ocorrência e ligação, preservar `volume_id`, `section`, `index_category`, `entity_type`, `source_page` ou arquivo da página do índice, `source_span` quando disponível, `ref_raw`, `destination_candidates` e o grau de verificação. A página original do índice deve poder ser aberta mesmo se nenhum destino textual for certificado.

A UI pode distinguir: **referência editorial impressa**, **destino físico localizado** e **ocorrência textual confirmada**. `certified: false` não autoriza dizer que a expressão aparece literalmente no OCR do destino. Valores vazios/ausentes devem ser explícitos. A distribuição `certified: true/false` na amostra estratificada permanece por medir; os 99,8315% de cobertura não respondem a essa pergunta.

## 6. Tradução em quatro idiomas: medições

O banco de obras contém 204.176 textos fonte distintos e 816.704 linhas de tradução, exatamente quatro por texto: `pt-br`, `en`, `fr`, `it`. Modelo registrado: `gpt-5-nano`. No banco alfabético anterior há 108.668 traduções, em quatro idiomas, para 26.964 textos fonte; os modelos registrados são `gpt-5-mini` e, predominantemente, `gpt-5.4-mini`. O catálogo unificado atual não possui tabela de traduções.

A coincidência literal de rótulos distintos do catálogo unificado com textos traduzidos existentes é 3.682 no banco de obras, 6.263 no alfabético antigo, **9.729 na união** (2,94% dos 331.068). Isso deixa 321.339 rótulos sem reaproveitamento literal. Mesmo entre os coincidentes, revisar casos cujo sentido dependa de seção, categoria ou contexto; a mesma palavra pode exigir traduções distintas. Tradução deve acompanhar o original, sem modificar a grafia editorial.

### Armazenamento publicado

Medição em 407 arquivos `web/public/indices/*.json.gz`: recompressão uniforme de cada JSON com e sem todos os campos `translation` deu **25.622.442 bytes** com tradução, **7.855.077 bytes** sem, diferença de **17.767.365 bytes gzip**. A diferença em JSON UTF-8 antes da compressão foi **62.378.474 bytes**. Portanto, as traduções representam aproximadamente 69,3% dos bytes gzip desses shards de obras. Esta é uma medição do export existente, não do site inteiro.

Os rótulos distintos do catálogo unificado somam 13,22 milhões de caracteres. Nas traduções alfabéticas anteriores, a razão média de comprimento traduzido/fonte foi 1,112 por idioma. Extrapolar quatro traduções dá cerca de 58,8 milhões de caracteres traduzidos. Usando a eficiência de compressão observada nos JSONs de obras como referência, **15–20 MB gzip adicionais** é um orçamento preliminar para traduções alfabéticas deduplicadas. Sharding, repetição por ocorrência, nomes próprios preservados e formato das chaves podem deslocar a cifra; medir em export piloto antes de fixar o orçamento. Quatro idiomas dentro de cada item seriam mais custosos em download por visita do que shards por idioma carregados sob demanda.

O banco de obras ocupa 1,63 GB no disco, mas isso inclui muitas outras tabelas. Medido com `dbstat`, sua tabela `index_translations` ocupa 189,17 MB e seus três índices associados, 42,60 MB. No alfabético antigo, a tabela `alphabetical_translations` ocupa 31,79 MB e seus quatro índices, 20,26 MB. Esses tamanhos SQLite são de armazenamento de trabalho, não payload para GitHub Pages.

### Custo de geração por API

O banco registra modelo e textos, **não registra tokens faturados nem gasto histórico**. O executor alfabético atual faz uma chamada por texto, pedindo quatro idiomas e incluindo um prompt de cerca de 1.014 caracteres para um caso simples; contexto variável aumenta a entrada. A estimativa abaixo supõe 80–110 milhões de tokens de entrada e 20–60 milhões de saída para 321.339 textos pendentes, incluindo JSON e uma faixa para raciocínio. Não foi possível contar tokens exatos nesta leitura offline porque o vocabulário do tokenizer não estava em cache.

| Referência de preço | Chamadas normais | Batch, se o executor for adaptado |
| --- | ---: | ---: |
| `gpt-5-nano` | US$ 12–30 | US$ 6–15 |
| `gpt-5.4-mini` | US$ 150–350 | US$ 75–175 |

Preços consultados em 14/11/2026: [GPT-5 nano](https://developers.openai.com/api/docs/models/gpt-5-nano), US$ 0,05/M tokens de entrada e US$ 0,40/M de saída; [GPT-5.4 mini](https://developers.openai.com/api/docs/models/gpt-5.4-mini), US$ 0,75/M de entrada e US$ 4,50/M de saída. A [Batch API](https://developers.openai.com/api/docs/guides/batch) informa desconto de 50%; o executor atual usa chamadas síncronas com `service_tier=flex`, portanto o desconto Batch **não é automático**. `gpt-5-nano` aparece como deprecated na documentação atual; disponibilidade deve ser conferida antes de um lote real. Reprocessamentos, revisões humanas e modelos diferentes não estão incluídos nas cifras.

## 7. Proposta de publicação estática

Fase publicável agora: índices alfabéticos por domínio `names`, `subjects`, `scripture`, com busca lexical, categoria e seção editoriais, ocorrências agrupadas sem perda de proveniência, referência impressa e destino físico com rótulo de evidência. O [plano de frontend](../../propostas/frontend_indices_alfabeticos.md) recomenda shards técnicos balanceados e páginas públicas por faixa lexical; esse princípio continua válido para o catálogo unificado, mas os números de sharding daquele estudo foram medidos no banco alfabético anterior e precisam de nova medição.

Estrutura mínima **proposta**, não contrato já implementado:

```json
{
  "schema_version": 1,
  "node_id": "lexical-context-id",
  "original": "Joannes",
  "editorial_category": "AUCTORES",
  "translations": {"pt-br": "João", "en": "John"},
  "entry_ids": ["item-id-1", "item-id-2"],
  "entries": [{
    "id": "item-id-1",
    "volume": "PL068",
    "section": "INDEX AUCTORUM VETERUM",
    "source_page": "index-page-pointer",
    "ref_raw": "printed-reference",
    "destinations": [{
      "page": "physical-page-pointer",
      "certified": false,
      "evidence_level": "physical_candidate"
    }]
  }],
  "edges": [{
    "target_node_id": "other-node-id",
    "type": "similar_to",
    "method": "filtered_knn",
    "score": 0.83,
    "evidence_entry_ids": ["item-id-1"]
  }]
}
```

O exemplo ilustra o esquema; os IDs, páginas e valores nele não descrevem um registro real. No export final, o dicionário de traduções pode ficar em shard separado por `locale`/ID para evitar repetir strings. Arestas editoriais, variantes adjudicadas e KNN exploratório devem manter tipos distintos. Top-K por nó com filtro e paginação evita exportar a matriz de similaridade ou os vetores brutos para GitHub Pages.

O catálogo pode complementar `keywords` com assuntos que o editor de fato indexou. Substituição direta e geral ainda não está demonstrada: keywords, rótulos editoriais e conceitos extraídos da página têm origem, cobertura e granularidade diferentes. Um agente RAG com backend próprio pode usar o catálogo para recuperar páginas e usar o grafo como expansão controlada; deve devolver as páginas/trechos que sustentam a resposta e distinguir referência editorial de texto confirmado.

## 8. Compatibilidade com o trabalho de knowledge graph

O [`kg-navigation-v1`](../../knowledge_graph/kg_navigation_v1.md) define **conceitos, argumentos, evidências e avisos locais à página**. Exige evidência localizável, preserva citações originais e rejeita locators inventados. Ele não fornece IDs globais para pessoas/assuntos nem arestas `AFFIRMS`/`REFUTES`. O [estado do grafo](../../knowledge_graph/estado_e_resultados_2026-11-01.md) registra explicitamente como etapa posterior a canonicalização entre páginas, resolução de homônimos, shards e publicação.

Assim, a proposta acima é uma **camada de navegação editorial separada**. Ela pode apontar para páginas e, futuramente, relacionar seus nós a conceitos locais validados. Não deve injetar rótulos do índice como hints proibidos no payload de extração `kg-navigation-v1`, nem tratar similaridade KNN como argumento comprovado. A integração exige uma relação explícita, versionada e com evidência entre ocorrência editorial, página e conceito local.

## 9. Decisões e medições pendentes

1. Fazer a amostra estratificada de 30–50 rótulos em PG, PL e PO, com raros/médios/frequentes, homônimos, topônimos, grego/orientais, remissões e fronteira nome/assunto. Conferir a **página original do índice** em cada decisão de categoria e de pai/filho.
2. Medir `certified: true/false` nos destinos da amostra, além da ocorrência literal no OCR, e fechar os rótulos de evidência da UI.
3. Comparar IDs e hashes do catálogo atual com a base vetorial efetiva; reembeddar só ausências e textos alterados. Testar top-K e limites de grau por categoria antes de publicar arestas.
4. Auditar ambiguidades de tradução por categoria/seção e selecionar um piloto pequeno, medindo tokens reais, qualidade e gzip do novo formato. Conservar original e revisão humana para termos críticos.
5. Gerar primeiro um export estático pequeno e medir download por página/idioma, top-K filtrado e navegação de 1–2 saltos. Só então fixar schema e orçamento global.
