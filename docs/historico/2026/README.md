# Experimentos e auditorias de 2026

[Voltar à documentação](../../README.md)

Cada relatório descreve uma execução específica. Caminhos em `data/` podem depender de resultados locais que ficaram fora do Git.

| Assunto | Registros |
|---|---|
| OCR | [Auditorias e pilotos de setembro](ocr/) |
| Busca e resumos | [Integração inicial do Indexador](indexador-custom-poc-handoff.md), [estudos e benchmark de busca](busca/) e [avaliação de resumos](benchmark_resumos_guardrails_hints_2026-08-24.md) |
| Índices de novembro | [Pilotos multimodais](multimodal/), [análise de formatos](parser/), [cobertura do catálogo](catalogo/) e [recuperação de destinos](recuperacao/) |
| Pipelines e catálogo onomástico | [Revisão das pipelines de índices](review_pipelines_indices_ocr_cer.md) e [auditorias do catálogo onomástico](onomasticos/) |
| Casos por coleção | [Patrologia Graeca](pg/), [Patrologia Latina](pl/) e [Patrologia Orientalis](po/) |

## Como interpretar os resultados

- A [prova de conceito do Indexador](indexador-custom-poc-handoff.md) antecede a integração no [fluxo de publicação](../../../.github/workflows/pages.yml).
- As [próximas ações de 3 de novembro](multimodal/alphabetical_multimodal_next_actions.md) tiveram seguimento nas revisões de [PG066](multimodal/alphabetical_multimodal_pg066_review.md) e [PG127, PO022 e PG113](multimodal/alphabetical_multimodal_next_volumes_review.md).
- O [levantamento inicial](catalogo/index_missing_volumes.md) encontrou 264 volumes ou partes representados. A [auditoria posterior](catalogo/index_missing_volumes_full_audit.md) registrou 266. Para reproduzir a seleção, consulte a [documentação das campanhas](../../indices/catalogo/index_campaign_regeneration.md).
