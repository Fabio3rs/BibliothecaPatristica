# Grafos da Patrística — documentação reunida

**[Pesquisa manual e agêntica, diagrama da q16 e proposta E2-R](pesquisa_e_grafo.md)**
**[E2-R · revisão contextual e reavaliação incremental](PL010-E2R.md)**
**[E4 · extração integrada e grafo temático dos resumos v2](PL010-E4.md)**

Este índice reúne o trabalho de descoberta do benchmark, o playground de extração,
as decisões de interpretação e os resultados observados. O objetivo é um **grafo
navegável da Patrística**, com fontes inspecionáveis e possibilidade de revisão.

**[Arquitetura, estado do piloto e marcos de validação](arquitetura_e_marcos.md)** — 28/12/2026. Da página física à busca multilíngue, com os resultados de D, E2 e o planejamento de J2.

**O [balanço de 26 de dezembro de 2026](estado_e_resultados_2026-12-26.md)**
reúne os estudos de tokens e fronteiras, a extração por obra, os cruzamentos
com índices e Bíblia, a reconciliação e os experimentos em aberto. No piloto PL010,
a delimitação reproduziu o manifesto manual e a reconciliação localizou 112 das
113 evidências. A avaliação semântica permanece aberta.

- [Métricas, hashes e pendências do piloto](snapshot_2026-12-26.json)
- [Prompts, literatura e proposta de teste de suporte textual](revisao_prompts_kg.md)
- [Histórico dos experimentos até 1 de novembro](estado_e_resultados_2026-11-01.md)

## Estudos de extração por obra

1. [Contagem de tokens e janelas de contexto](kg_tokens_por_obra.md) compara o rateio com o envio dos intervalos físicos completos.
2. [Delimitação dos índices](kg_delimitacao_indices.md) quantifica lacunas e sobreposições e inclui uma [lista de 148 entradas para revisão](kg_pendencias_indices.md).
3. [Piloto PL010](kg_piloto_pl010.md) verifica trechos de Hilário e Auxêncio e propõe a comparação entre contexto e escopo de extração.
4. [Playground em C++23 por obra](kg_work_cpp.md) delimita trechos UTF-8 e prepara, envia ou reproduz pedidos de extração por obra e seção.
5. [Resumos v2 e fronteiras das obras](kg_resumos_v2.md) avalia a cobertura do banco e as transições no piloto PL010.
6. [POC de delimitação em C++23](kg_boundaries_cpp.md) gera um manifesto candidato e cruza rubricas e referências bíblicas.
7. [Busca híbrida e candidatos a relações](kg_search_cpp.md) compara embeddings locais, busca lexical e referências no PL010.
8. [Índice de questões por obra](kg_index_cpp.md) separa titular, voz, referências e relações entre argumentos com evidência verificável.
9. [Índice v2 com âncoras integradas](kg_index_v2_cpp.md) reconcilia grafias, recortes de OCR e formas latinas.
10. [Referências bíblicas e vínculos por extremidade](kg_scripture_cpp.md) documenta o inventário sem LLM e a auditoria de suporte no replay.
11. [Inventário offline por volume](kg_volume_cpp.md) identifica obras candidatas, páginas compartilhadas e pendências de delimitação.
12. [Fronteiras v2 e planejamento por seção](kg_boundaries_v2_cpp.md) cruza os índices, os resumos e o OCR e simula chamadas por orçamento.
13. [Obra integral, contexto e agrupamentos](kg_mix_cpp.md) compara cinco estratégias nos mesmos trechos dos Fragmenta historica.
14. [Recuperação no meio da janela](kg_contexto_posicao.md) reúne os resultados para GPT‑6.2 e 6.3 e propõe um teste no PL010.
15. [Expansão do KG por tamanho do OCR](kg_expansion_cpp.md) mede a saída visível, o raciocínio informado e a densidade das extrações.
16. [Contexto de leitura e escopo de extração](kg_contexto_escopo.md) compara as citações de cada unidade nas extrações isolada, contextualizada e integral.
17. [Censo de tokens do OCR](kg_token_census.md) mede páginas, blocos e obras e simula os cortes de 8k a 12k.

## Leitura principal

| Documento | Conteúdo |
|---|---|
| [Estado, decisões e resultados](estado_e_resultados_2026-11-01.md) | Relato consolidado em português: o que foi construído, o que observamos, decisões, resultados e próximos passos. |
| [Fotografia dos registros](snapshot_2026-11-01.json) | Contagens e metadados selecionados, consultados em leitura; inclui momento da captura e resultados dos testes já registrados. |
| [Manual do playground](kg_extractor_playground.md) | Arquitetura, CLI/UI, providers, fontes, persistência, comparação, execução contínua e limites operacionais. |
| [Comparação offline em C++23](kg_prompts_cpp.md) | Dez configurações de prompts com OCR, com e sem unidades estruturais, sem dependência de Python. |
| [Validação offline em C++23](kg_validation_cpp.md) | Contrato de navegação, integridade Unicode, localização de citações e comparação com 12 respostas arquivadas. |
| [Extração por provedor em C++23](kg_provider_cpp.md) | Preparação, envio opcional, reprodução e validação de uma página com Ollama ou Chat Completions. |
| [Experimentos em lote](kg_batch_cpp.md) | Matriz de páginas, modelos e prompts, fila SQLite e concorrência em C++23. |
| [Avaliação de extrações](kg_evaluation_cpp.md) | Evidências, cobertura de rótulos, redundância, tokens e latência por configuração. |
| [Revisão semântica com segundo modelo](kg_judge_cpp.md) | Parecer por conceito, argumento e vínculo, com conferência local de IDs e citações. |
| [Confiança autodeclarada](kg_model_confidence.md) | Pesquisa consultada, protocolo por item, implementação e plano de calibração. |
| [A/B de navegação v2.3](navigation_ab_v23.md) | Experimento de assuntos e comparação offline do localizador de evidências. |
| [A/B/C de atribuição v2.4](stance_ab_v24.md) | Novo experimento preparado, prompts com conferência final e exemplos contrastivos, comandos e defeito conhecido do resumo no caso Dodwell. |
| [A/B/C/D de semântica v2.5](semantics_ab_v25.md) | Ampliação com definições operacionais dos objetos e cobertura de argumentos; 256 chamadas preparadas, comandos e critérios de revisão. |
| [Benchmark de conferência v1](verification_benchmark_v1.md) | D congelado versus D com uma segunda passagem; 24 chamadas planejadas, revisão cega e diagnóstico de busca A/D. |
| [Ferramentas de benchmark](../../tools/knowledge_graph/benchmarks/README.md) | Comandos de descoberta, seleção, preparação e validação dos artefatos. |

## Relatórios e evidências locais

Os links abaixo apontam para artefatos reais em `.work/`, diretório ignorado pelo
Git. São registros de trabalho; não substituem uma avaliação independente.

| Registro | O que documenta |
|---|---|
| [Descoberta do benchmark](../../.work/kg_benchmark_v1/discovery_report.md) | Distribuições, exemplos com locadores, lacunas, pares e pacotes de revisão. |
| [Manifesto do benchmark](../../.work/kg_benchmark_v1/manifest.json) | Escopo shadow, seed, hashes e inventário dos pacotes. |
| [Auditoria de shadow](../../.work/kg_benchmark_shadow_audit/audit.json) | Por que término de geração não significou promoção; situação dos lotes PG na auditoria. |
| [Revalidação administrativa](../../.work/kg_benchmark_shadow_audit/administrative_revalidation.json) | Replay de 13 respostas, sem regravar gerações nem chamar modelos. |
| [Run 5 — Gemma4](../../.work/kg_playground_review/run5/review.md) | Primeira revisão detalhada do grafo de PG026:71. |
| [Run 9 — Muse](../../.work/kg_playground_review/run9/review.md) | Boa cobertura conceitual, mas erros de atribuição apesar de citações localizadas. |
| [Run 13 — Muse](../../.work/kg_playground_review/run13/review.md) | Melhoria nas atribuições, ausência do autor e limites das notas de confiança. |
| [Runs 20 e 21 — Muse](../../.work/kg_playground_review/runs20_21/review.md) | Texto bilíngue, autoria, variabilidade e esclarecimento do critério de navegação. Ler os adendos finais junto da crítica inicial. |
| [Executor e browser — Native Lab](../../.work/kg_corpus_runner/validation.md) | Testes, processos, retomada, WAL, monitor e capturas desktop/mobile. |
| [Dry-run com OCR divergente](../../.work/kg_source_drift/real-proof.json) | PG001:3 preparada com as duas proveniências preservadas, sem inferência. |
| [Política aplicada à campanha](../../.work/kg_source_drift/campaign-policy.json) | Autorização persistida para usar OCR atual quando difere do histórico. |
| [Preflight A/B/C v2.4](../../.work/kg_ab_stance_v24/preflight.json) | 32 páginas, 192 chamadas independentes congeladas, sem inferência na preparação. |
| [Preflight A/B/C/D v2.5](../../.work/kg_ab_semantics_v25/preflight.json) | Mesmas 32 páginas e braços A/B/C, mais D; usar este novo experimento para a comparação ampliada. |
| [Resumo e Dodwell — PG001:595](../../.work/kg_ab_stance_v24/source_quality_note.md) | Contradição resumo/OCR e distinção entre erro da entrada e atribuição incorreta na run 1083. |

## Contratos e prompts

| Arquivo | Papel |
|---|---|
| [Schema v1](../../scripts/playgrounds/kg-extraction-v1.schema.json) | Contrato inicial do starter kit, preservado. |
| [Schema v2](../../tools/knowledge_graph/schemas/kg-extraction-v2.schema.json) | Contrato com confiança autodeclarada por conceito, entidade, proposição, evento e relação. |
| [Registro de prompts](../../tools/knowledge_graph/prompts/registry.json) | Variantes versionadas e composição de cada prompt. |
| [Prompt-base v1.4](../../tools/knowledge_graph/prompts/extract_concepts_v1.4.system.txt) | Atribuição, cobertura do autor e tratamento de texto original/tradução. |
| [Protocolo de confiança](../../tools/knowledge_graph/prompts/model_confidence_v2.txt) | Regras usadas pelas variantes `*-confidence`. |
| [Starter kit original](../../scripts/playgrounds/kg-extractor-playground-README.md) | Especificação inicial; consultar o manual atual para o comportamento implementado. |

## Pacote histórico de novembro

O pacote local [kg_documentacao_2026-11-01.zip](../../.work/kg_documentation_2026-11-01/kg_documentacao_2026-11-01.zip)
reúne documentos daquela data, relatórios de revisão, contratos, prompts, pequenos comprovantes
e um inventário SHA-256. Mantém os caminhos relativos do repositório.

É um pacote documental: não inclui bancos, chaves, imagens do corpus, respostas brutas
com payloads extensos, páginas/pacotes do holdout ou código completo da aplicação.
Referências ao código exigem o checkout do repositório. Para reproduzir experimentos,
preservar separadamente o banco do playground e seus assets; para reproduzir o
benchmark, preservar o diretório completo `.work/kg_benchmark_v1/`.

As revisões são provisórias e revisáveis. `completed`, citação localizada e confiança
alta representam coisas diferentes; nenhum deles, sozinho, equivale a gold histórico.
