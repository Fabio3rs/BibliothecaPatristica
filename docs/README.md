# Documentação da BibliothecaPatristica

O [pipeline técnico](PIPELINE.md) acompanha uma página desde o PDF até a publicação. Para conferir uma página com o Tesseract, comece pelo [guia dos utilitários C++](../tools/ocr/README.md).

## OCR e treinamento

| Quero | Onde consultar |
|---|---|
| Interpretar XML, blocos e ordem de leitura | [Formato do corpus](ocr/CORPUS_OCR_FORMAT.md) |
| Escolher o modelo por região e reconstruir a página | [OCR regional e de página](../tools/ocr/README.md) |
| Comparar leituras anteriores da página | [Versionamento de OCR](ocr/VERSIONAMENTO_OCR.md) e [oficina de layout](ocr/OCR_LAYOUT_WORKBENCH.md) |
| Avaliar recortes ou testar dicas de reconhecimento | [Avaliação JEV](ocr/JEV_OCR.md) e [experimentos A/B](ocr/OCR_AB_HINTS.md) |
| Preparar material de treinamento | [Exportação de LSTMF](training/EXPORT_TRAINING_BUNDLES.md) e [proposta de geração sintética](propostas/TEXT2IMAGEPATRISTICA.md) |

## Índices

Os contratos abaixo permanecem na raiz de `docs/`. Os extratores e as instruções de trabalho usam esses caminhos, e o conteúdo de alguns arquivos integra os prompts.

- **Classificação** — [taxonomia PG e PL](taxonomia_indices.md), [taxonomia PO](taxonomia_indices_po.md) e [levantamento dos índices alfabéticos](levantamento_indices_alfabeticos.md).
- **Leitura editorial** — [contrato do extrator](contrato_extrator_indices_alfabeticos.md), [interpretação](contrato_interpretacao_indices.md), [dicionário de campos](dicionario_campos_indices_alfabeticos.md) e [glossário de notação](glossario_notacao_editorial_indices.md).
- **Execução** — [estratégia](estrategia_pipeline_extracao_indices_alfabeticos.md), [dúvidas frequentes](duvidas_frequentes_extracao_indices_alfabeticos.md) e [extração por etapas](indices/extracao/pipeline_dividir_para_analisar.md).
- **Referências bíblicas** — [normalização](normalizacao_indices_biblicos.md) e [extração determinística](indices/escrituras/pipeline_citacoes_biblicas_deterministicas.md).
- **Catálogo experimental** — [recuperação de destinos](indices/recuperacao/), [consolidação da busca](indices/catalogo/index_search_consolidation.md), [regeneração das campanhas](indices/catalogo/index_campaign_regeneration.md) e [tradução onomástica](indices/onomasticos/onomastic_catalog_translation.md).

Antes de mover ou editar evidências, confira o [registro das decisões específicas](indices/catalogo/index_specific_overrides.md). O [manifesto de preservação](fixtures/index_rebuild/overrides/save_manifest.json) registra os caminhos a partir da raiz do repositório, tamanhos em bytes e hashes SHA-256. Os arquivos em [fixtures](fixtures/), [data](data/) e [examples](examples/) também alimentam scripts.

## Resumos, busca e pesquisa

- [Pipeline de resumos v2](resumos/pipeline_resumos_v2.md), [operação do piloto](resumos/poc_resumos_v2_operacao_2026-08-24.md) e [reparo da ordem temporal](resumos/fix_time_breaks.md).
- [Busca publicada](PIPELINE.md#busca-web-patrologiaindexer), [estudos de busca](historico/2026/busca/) e [grafo de conhecimento](knowledge_graph/README.md).
- Unificação semântica de saídas de modelos em [português](artigos/LLM_unification_paper.md) e [inglês](artigos/LLM_unification_paper_en.md).

## Propostas e histórico

[Propostas](propostas/) reúne desenhos em discussão. O [histórico de 2026](historico/2026/README.md) preserva auditorias, experimentos e resultados por coleção. Confira a data e o conjunto de dados antes de reutilizar uma contagem ou repetir um comando.
