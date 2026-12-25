# Plano de expansão semântica ponderada no PatrologiaIndexer

## Objetivo

Ampliar a busca do site estático com candidatos semânticos pré-computados. A forma digitada recebe um bônus, e uma correspondência forte por uma alternativa pode superá-la. Uma página que menciona «palavra» de passagem pode ficar abaixo de uma página cujo tema é expresso por «verbum». O modo literal continua disponível para quem procura uma forma específica.

O modelo roda durante a geração dos artefatos. O GitHub Pages serve os shards, e o runtime JS/WASM calcula a relevância a partir dos postings existentes. A correspondência literal se refere ao conteúdo indexado, que inclui resumos e palavras-chave, além de outros metadados. [Montagem dos registros](../../tools/build_search_indexador_from_shards.mjs#L172)

## Referência do Elasticsearch

O Elasticsearch permite expandir sinônimos na consulta e reutilizar o índice invertido quando as regras mudam. O `dis_max` recupera a união das cláusulas e usa o maior score por documento. Seu `tie_breaker` permite acrescentar uma fração dos demais scores. As cláusulas booleanas controlam quais grupos são obrigatórios, e filtros podem restringir documentos sem contribuir para a pontuação. [Sinônimos em tempo de consulta](https://www.elastic.co/docs/solutions/search/full-text/search-with-synonyms) · [dis_max](https://www.elastic.co/docs/reference/query-languages/query-dsl/query-dsl-dis-max-query) · [Consulta booleana](https://www.elastic.co/docs/reference/query-languages/query-dsl/query-dsl-bool-query)

A adaptação usa `dis_max` dentro de cada grupo de alternativas e começa com `tie_breaker = 0`. O cosseno é um sinal para encontrar e pesar candidatos. Equivalência, tradução e associação temática podem exigir pesos diferentes após revisão de exemplos reais.

## Ranking proposto

Para cada termo original, construir um grupo com o termo digitado e até cinco alternativas. A contribuição de um termo para um documento já é calculada no `searchDsl()` com importância global, importância local e frequência logarítmica. Multiplicar essa contribuição pelo peso da alternativa e manter o maior valor no grupo. [Runtime de busca](../../.work/PatrologiaIndexer/wasmsrc/indexador-lib.js#L1146)

```text
score_grupo(documento) = max(score_base(documento, termo) × peso(termo))
```

Como ponto de partida experimental, usar peso literal de 1,20 e, para alternativas, testar o cosseno positivo diretamente após um corte calibrado na amostra. Com peso de 0,85 para `verbum`, um score base de 8 produz 6,8. Uma ocorrência literal com score base de 4 produz 4,8. Esses valores ilustram a ordenação e não são medições do corpus.

Aplicar a lógica booleana original aos grupos elegíveis. `A && B` passa a exigir uma correspondência em cada grupo e `A || B` aceita qualquer grupo. Somar contribuições entre grupos e contar cobertura sobre os termos originais. Se uma alternativa for também um termo explícito de outro grupo, reservar a ocorrência ao grupo explícito. Se o mesmo termo recuperado for o único apoio de dois grupos obrigatórios, evitar que uma única correspondência satisfaça ambos. Testar esses casos antes de habilitar a expansão em consultas compostas.

## Implementação

1. **Fixar a linha de base.** Registrar o `build_id` do índice e os primeiros resultados, filtros e tempos da busca atual para um conjunto pequeno de consultas. Incluir consultas em português, latim e grego, expressões como `verbum Dei`, nomes próprios, termos ambíguos e consultas sem resultado. Revisar manualmente se os novos documentos são pertinentes à intenção.
2. **Gerar shards piloto.** Ler os termos e os IDs de `words_<id>.gz` com o leitor PIWL existente. Recuperar vetores do cache pela função `cache_key`, começando pela configuração verificada `qwen3-embedding:0.6b` de 1.024 dimensões. Calcular top-k por cosseno numa amostra, reutilizando a busca exata como referência. Para ampliar, cronometrar a geração e comparar recall@5 contra essa referência caso seja usado um índice aproximado. Eliminar a própria chave, duplicatas e candidatos ausentes do índice. [Leitor PIWL e chave do cache](../../vocab_umap_playground/vocabulary_umap.py) · [K-NN exato](../../vocab_umap_playground/knn_recall.py)
3. **Definir o contrato estático.** Gerar `similar_<id>.txt.gz` ao lado dos shards de busca, preservando os IDs do `index.map`. Cada linha UTF-8 contém a chave normalizada, um espaço e um array JSON ordenado. Registrar no manifesto a versão do formato, o `build_id` compatível, a versão dos dados semânticos, o modelo, a dimensão, o top-k e quais IDs foram gerados. Gerar arquivos determinísticos e produzir um relatório de cobertura. [Resolução de shard](../../.work/PatrologiaIndexer/include/InvertedIndex.hpp#L295)

   ```text
   palavra [{"word":"verbum","knn":0.85}]
   ```

4. **Carregar os vizinhos na consulta.** Reutilizar o tokenizador e o roteamento exato do Indexador. Buscar sob demanda somente os shards dos termos elegíveis, compartilhar carregamentos simultâneos e reutilizar o cache de assets. Ler o texto descomprimido, delimitar a chave pelo primeiro espaço e validar a lista antes de criar os grupos. Vincular a leitura ao cancelamento da consulta. Quando faltar uma chave ou um shard, ou o manifesto for incompatível, usar os termos originais. Começar com consultas simples e chaves compostas já indexadas, como `verbum_dei`. Estender a expansão a consultas booleanas após validar precedência e cobertura. Aspas e modo explícito de frase ou termo literal seguem o caminho literal. [Chaves de expressões e consultas atuais](../../web/src/components/pages/SearchPage.astro#L895)
5. **Pontuar no runtime.** Carregar uma vez os postings dos termos originais e das alternativas selecionadas. Avaliar elegibilidade e pontuação antes da paginação, com desempate determinístico. Tratar coleção, volume e livro como restrições sem peso na ramificação semântica, embora hoje sejam acrescentados como termos da DSL. Garantir que a mesclagem do Astro respeite o score final quando houver mais de um índice. Fazer a alteração na fonte de `PatrologiaIndexer` e distribuir o runtime pela release consumida pelo workflow. [Paginação e mesclagem](../../web/src/components/pages/SearchPage.astro#L916) · [Workflow do GitHub Pages](../../.github/workflows/pages.yml#L47)
6. **Medir e publicar.** Comparar em paralelo busca atual, prioridade literal rígida e ranking por máximos ponderados. Medir relevância nos dez primeiros resultados, posição do primeiro resultado útil, resultados adicionais úteis, p50/p95 de latência e bytes de shards semânticos e postings em cache frio e quente. Publicar primeiro como opção de busca, usando artefatos com versão compatível com o índice efetivamente servido. Decidir a ativação padrão e o top-k a partir da avaliação. Manter o cache SQLite e os vetores no ambiente de geração.

## Verificação

- **Gerador e leitura** — validar UTF-8, termos compostos, correspondência de ID, ordem determinística, scores finitos, deduplicação, linha inválida e arquivo gzip incompleto.
- **Ranking** — verificar que um literal ganha em condições equivalentes, que uma alternativa forte pode ultrapassar um literal fraco, que variantes do mesmo grupo não acumulam pontos e que filtros não recebem bônus. Cobrir a mesma alternativa ligada a dois grupos, precedência booleana, ausência de duplicatas entre páginas e equivalência do modo literal com a linha de base.
- **Web e publicação** — rodar os testes focados do runtime, `npm run check` e `npm run build`. Validar a busca local via Playwright com desktop e mobile, console e rede. Confirmar que o site solicita os arquivos pelo caminho com a base do GitHub Pages, que a expansão é carregada sob demanda e que uma falha de carregamento preserva a busca literal.

## Custo preliminar

O índice local em `web/dist` contém 1.278 shards de sugestões e 920.219 termos. Destes, 908.162 estão no vocabulário usado para embeddings. Em uma amostra de 50 shards reais, o formato de texto gzip com cinco vizinhos deu 17 kB de download mediano por shard e 45 kB no percentil 90. O total extrapolado foi 29 MB. Uma amostragem diferente deu 41 MB para o mesmo top-k. Usar aproximadamente 30–41 MB para dimensionar o piloto, pois os candidatos e a compressão podem mudar na execução completa. O custo dos postings adicionais deve ser medido separadamente.
