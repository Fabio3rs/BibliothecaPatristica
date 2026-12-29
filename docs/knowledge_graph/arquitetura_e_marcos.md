# Da página ao grafo pesquisável

Balanço de 28/12/2026. O caminho D → E2 → J2 foi exercitado em um recorte
de uma obra latina. D e E2 tiveram inferências reais. J2 teve planejamento
com OCR real e testes de transporte com respostas simuladas. A publicação
do grafo e a resolução entre obras são propostas.

## Três estruturas que precisam permanecer distintas

| Estrutura | Identidade e relações |
|---|---|
| Fonte física | Coleção, volume, arquivo, página física, versão de OCR, bloco, intervalo UTF-8. Página ou coluna impressa é outra coordenada. |
| Estrutura editorial | Obra, testemunho ou edição, subdivisões recursivas, documentos citados, prefácios, aparato e notas. Uma unidade pode ter vários trechos e uma página pode servir a várias unidades. |
| Processamento | Manifesto versionado, janela, alvo, contexto, execução, modelo e contrato. Uma janela pode atravessar subdivisões e uma subdivisão pode exigir várias chamadas. |

O índice local contém 4.788 entradas em 407 volumes. Uma entrada é uma
ocorrência de catálogo no volume. Reservar uma identidade intelectual própria
para reunir continuações, edições, traduções e atribuições disputadas, mantendo
o caminho de volta a cada ocorrência. Permitir hierarquia de profundidade
variável e divisões paralelas. Verificar onde a distinção é necessária antes
de promover alinhamentos automáticos.

No [censo](kg_token_census.md), 288.278 arquivos somaram 603.332.823 tokens de
páginas e 3.216.509 blocos. É uma fotografia anterior a reparos de OCR.
O [diagnóstico de limites](kg_delimitacao_indices.md) encontrou 1.684
entradas com limites explícitos ordenados e páginas exclusivas, 1.310 com
limites ordenados mas páginas compartilhadas e 1.794 sem ambos os extremos
localizados em ordem. Uma estimativa de fim serve para planejar. A delimitação
publicável precisa de verificação no texto.

## O que o piloto demonstra

1. [Fronteiras v2](kg_boundaries_v2_cpp.md) combinou índices, resumos e OCR
   no PL010. O plano local identificou 13 candidatos e bloqueou dois de 15
   registros. De Trinitate tem 12 livros candidatos e pendências nas páginas
   58 e 87. A outra pendência é a página 457 do prefácio de Nicolau Fabro.
2. O manifesto dos Fragmenta historica tem 216 trechos em 15 seções. O
   [experimento D](kg_contexto_escopo.md) usou os primeiros 113 trechos,
   páginas físicas 318–343, com 31.225 tokens de alvo. As quatro chamadas
   somaram 42.385 tokens de OCR incluindo a vizinhança. O primeiro fragmento
   termina na página 320. A primeira janela termina na 323. Os dois usos de
   s1 têm escopos diferentes. Registrar a associação por intervalos.
3. A [consolidação E2](PL010-consolidacao.md) revisada recebeu 153 argumentos,
   50 conceitos e 175 evidências. Produziu 76 entidades locais, 45 grupos
   conceituais, 30 questões, 249 posições e 62 relações estruturalmente
   elegíveis. A cobertura de 153 argumentos mede o reaproveitamento da
   extração D. Não mede a fração das teses presentes no OCR. Os cortes e
   omissões assinalados na extração continuam relevantes.
4. O [juiz J2](kg_relation_judge.md) planejou 79 pares em 25 pedidos,
   estimados em 158.809 tokens de entrada. O lote 12 mede 4.647 tokens para
   três pares sobre a duração do reino. Ainda não há pareceres reais de J2.
   A [busca híbrida](kg_search_cpp.md) e o [índice com âncoras](kg_index_v2_cpp.md)
   usaram outro recorte, páginas 309–313. Seus resultados não medem a
   qualidade das relações dos Fragmenta.

## Modelo persistente proposto

- Conservar extrações brutas e versões das fontes. Separar objetos locais
  de cada chamada das identidades estáveis citáveis pelo site. Evitar usar
  tradução, rótulo, número de lote ou docid transitório como ID global.
- Uma posição articula uma proposição em uma questão e aponta para argumento,
  titular, apresentador, modalidade e evidências. Guardar autoria da obra,
  autoria do documento inserido e voz editorial separadamente. Uma acusação
  é evidência de uma atribuição. A verdade da atribuição exige outra avaliação.
- Uma relação conecta posições, registra predicado, direção, escopo e
  evidências das duas pontas. Pareceres independentes e revisão humana são
  registros adicionais. Distinguir elegibilidade estrutural, apoio semântico
  e estado de publicação. Permitir desfazer fusões sem perder os IDs originais.
- Manter a versão do preparo do OCR, hash, localizador, citação e mapeamento
  para a página bruta. O preparo remove algumas hifenizações. Um deslocamento
  no texto preparado pode apontar para outro caractere no original. Uma
  mudança de fonte deve invalidar ou reconfirmar somente os derivados afetados.
- Construir o grafo da obra a partir de partes e depois alinhar obras por
  candidatos lexicais, variantes de nomes, referências e busca vetorial.
  Comparar candidatos com evidências. Não deduzir influência histórica da
  semelhança ou fundir questões só porque citam o mesmo versículo.

## Publicação e idiomas propostos

O [gerador de busca](../../tools/build_search_indexador_from_shards.mjs) já
incorpora resumos, traduções disponíveis, autor, obra e palavras-chave.
O [gerador de índices](../../tools/build_indices_indexador_from_json.mjs)
considera formas originais, de busca e traduzidas. O [workflow](../../.github/workflows/pages.yml)
gera índices estáticos PatrologiaIndexer e vínculos entre referências
bíblicas e docids. O modelo de arquivos auxiliares pode servir ao KG.

1. Gerar fora do navegador um catálogo versionado, arquivos por obra e
   vizinhanças por questão ou entidade. Um mapa adicional liga a página
   física aos IDs do KG. Recriar a ponte para docids a cada versão do índice.
2. Indexar títulos, aliases, questões e textos de posições em uma coleção
   própria. Consultar em paralelo à busca por página. Medir relevância antes
   de combinar pontuações. Oferecer retorno ao visualizador e à fonte bruta.
3. Guardar rótulos, aliases, perguntas e paráfrases por idioma e versão,
   ligados ao ID comum. Preservar grafia original e proveniência da tradução.
   Testar busca por nome original, tradução e transliteração. A interface
   Astro já declara pt-br, en, it e fr. Isso não estabelece cobertura das
   traduções do corpus.
4. Medir tamanho comprimido e publicado, downloads por consulta, memória,
   latência em celular e duração do build. Verificar URLs profundas e IDs
   após reindexação. Publicar somente os dados selecionados, sem bancos,
   envelopes do provedor ou credenciais. A publicação não deve disparar LLM.

## Ordem de validação proposta

| Marco | Teste decisivo |
|---|---|
| Um lote J2 real | Conferir q17 linha por linha, depois um lote difícil e um com controles. Separar erro de OCR, evidência, voz, predicado e direção. |
| Uma obra completa | Percorrer os 15 fragmentos, auditar omissões e duplicações em cortes, vínculos internos às janelas e entre elas, custos e retomada. |
| Duas obras | Resolver nomes e questões entre obras, com homônimos e posições contrárias. Verificar que uma referência continua válida após reprocessar uma delas. |
| Publicação mínima | Da consulta à questão, às posições e à citação literal no visualizador. Testar um segundo idioma e comparar com a busca atual. |
| Amostra PG, PL e PO | Incluir grego, latim, material bilíngue, escrita da direita para a esquerda, notas, índices, páginas compartilhadas e obras longas e curtas. |
| Campanha incremental | Congelar versões, estimar custo por estrato, limitar gastos, testar falha e retomada, exportar deltas e reconciliar contagens por volume. |

A revisão humana deve incluir passagens sorteadas diretamente do OCR e pares
ausentes das inferências. A concordância do juiz com os extratores sobre
candidatos selecionados não revela sozinha quantas relações foram perdidas.
