# PG069: auditoria das referências de Rachel

Atualização de 2026-11-05: a [auditoria de proveniência e novos fac-símiles](pg069_facsimile_provenance_review.md)
localizou a divisão de Rachel no payload anterior ao SQLite, recuperou o OCR
histórico e conferiu também Pax. Para Pax, os arquivos pertinentes 144 e 145
já estavam nos ranks 1 e 7; o antigo destino 96 usa outra numeração.

2026-11-04. Conferência pelo assistente de OCR e fac-símiles locais; não é
revisão humana independente. Nenhuma inferência de API, alteração do SQLite
principal ou promoção de resolução. Fontes, hashes e rankings estão em
`data/index_retrieval/rachel_manual_audit_001/audit.json`.

## A numeração do gabarito estava errada

O índice analítico, no arquivo físico 740, declara:

> Revocatur lector ad numeros typis grandioribus in textu expressos.

O leitor é remetido aos números impressos em tipos maiores **dentro do texto**.
Eles não são as colunas Migne dos cabeçalhos. A edição histórica responsável
por esses números não foi identificada nesta auditoria.

O arquivo físico 743 contém:

> Rachel formosa typus Ecclesiæ ex gentibus collectæ, 123, 124, 130, 184.

A consulta congelada `PG069:entry:01:0810` perdeu `Rachel formosa`, ficando
apenas `typus Ecclesiæ ex gentibus collectæ`. Além disso, seus destinos
conhecidos associam 130 ao arquivo 81 e 184 ao arquivo 108: são correspondências
com números de cabeçalho, incompatíveis com a declaração editorial.

O arquivo 81 fala de Abraão, sacrifício e Cristo, com uma menção à Igreja dos
gentios como esposa. O arquivo 108 fala de Rebecca e sua interpretação como
Igreja. Portanto, uma resposta semântica positiva para o conceito genérico
não demonstra que sejam os locais citados pelo verbete de Rachel. Essa é uma
explicação plausível para a aceitação anterior por Jev; não uma auditoria
completa das chamadas ou de seu raciocínio.

## Marcadores conferidos visualmente

| Referência impressa | Arquivos físicos que contêm o intervalo | Evidência |
|---|---|---|
| 123 | 116–117 | Marcador 123 em 116; Jacob dá água às ovelhas de Rachel; continuação no início de 117 até 124. |
| 124 | 117 | Após o marcador: `Tribuat autem quis ei, et quidem merito, figuram Ecclesiæ ex gentibus.` |
| 130 | 121–122 | Após 130: `Rachel autem juniorem, hoc est, Ecclesiam ex gentibus sibi despondet`; a frase continua em 122, antes de 131. |
| 184 | 163–164 | Marcador 184 em 163, seguido da comparação Rachel/Lia; antes de 185 em 164: `Vidit enim Ecclesia ex gentibus gloriam Christi`. |

São intervalos parciais dos arquivos físicos, delimitados pelos marcadores,
não afirmações de que todo o conteúdo dessas páginas seja sobre o conceito.
Os fac-símiles usados são `teste/PG069/images/PG069-{n}.png`, para
740, 743, 116, 117, 121, 122, 163 e 164. Os caminhos OCR correspondentes e
hashes constam no JSON. Há erros nos próprios cabeçalhos transcritos pelo OCR,
o que reforça a necessidade de preservar a evidência visual.

## O que o ranking existente realmente mostra

Rankings de `xml_context_volume_001`, variante chunks/instruct, contra 745
páginas elegíveis; consulta original sem Rachel, sem recalcular embeddings:

| Arquivo físico | Rank | Cosseno | Observação |
|---|---:|---:|---|
| 117 | 47 | 0,5185 | Declaração explícita da tipologia, no intervalo 124. |
| 121 | 24 | 0,5390 | Rachel como Igreja dos gentios, intervalo 130. |
| 164 | 26 | 0,5378 | Continuação do intervalo 184, antes do marcador 185. |
| 116 | 145 | 0,4722 | Início de 123; Rachel aparece perto do final físico. |
| 122 | 298 | 0,4350 | Continuação de 130 e outros assuntos. |
| 163 | 574 | 0,3873 | Início de 184; comparação continua em 164. |

O arquivo 120, contexto próximo sobre Rachel, está no rank 13. Isso não o
transforma automaticamente em destino das quatro ocorrências citadas.
O antigo positivo 108 está no rank 7, mas trata de Rebecca: proximidade
temática real, localização editorial errada.

Assim, top 20 ainda não recupera os três arquivos com as passagens explícitas
destacadas acima. Top 30 recupera 121 e 164; 117 está no top 50. Isso não é
um novo benchmark validado: primeiro é necessário definir e revisar os spans
corretos por ocorrência, distinguindo recuperação do trecho relevante de
cobertura integral de uma página editorial que atravessa arquivos físicos.

## Consequências e próximos passos

### Reutilização dos localizadores existentes

A pipeline já chama `editorial_page_estimator.estimate_editorial_pages` em
`alphabetical_compact_driver.py` e `alphabetical_analysis_pipeline.py`.
`index_target_locator.py` combina essas estimativas com texto e números do
corpo. A validação de sequência de cabeçalhos não comprova, por si só, que o
índice use essa numeração.

Para os números internos, já existe
`scripts/audit_alphabetical_numbering.py`: `build_series` extrai ocorrências
do corpo por idioma e `supported_sequence_nodes` procura cadeias locais.
Foi executado sem âncoras injetadas, sobre blocos latinos dos arquivos
110–126 e 158–168. Encontrou suporte para 123→116, 124→117, 125→117,
130→121, 131→122, 184→163 e 185→164. Evidências em
`data/index_retrieval/rachel_manual_audit_001/existing_sequence_probe.json`.
As janelas foram escolhidas após a inspeção visual; não representam um teste
independente contra todo o volume. A função não aplica nenhuma resolução.

O auditor genérico busca o arquivo que contém o marcador, mas documenta que
não pesquisa automaticamente sua continuação. A lógica de delimitar n até
n+1 já está em `scripts/audit_pg040_concordance.py::build_intervals`, utilizada
por `deepscan_index_jev.py`. Essa implementação contém escopo, idioma e limites
específicos de PG040: reutilizar a lógica, sem transportar a identidade da
edição de Antuérpia ou esses limites para PG069.

### Tratamento dos resultados

- Os resultados antigos continuam preservados, mas não medem corretamente
  a recuperação editorial de Rachel. Não atribuir sua falha apenas ao Qwen.
- O ensaio `hybrid_pg069_001` chegou a 100% de recall contra os rótulos antigos
  ao usar cabeçalhos. Isso reproduz o erro do gabarito; **não é sucesso de
  localização**. O diretório recebeu `quality_audit.json` sem apagar resultados.
- O novo experimento híbrido rejeita `--header-section
  PG069:alpha:analytic_subject:001`. Essa proteção vale para esta seção,
  não para todos os índices do volume. Sem mapa, permanece a seleção semântica.
- Revisar os demais rótulos dessa seção, inclusive Pax, antes de usar suas
  métricas como qualidade. Pax não foi conferido visualmente nesta auditoria.
- Preparar um mapa dos marcadores internos com continuidades e evidências;
  usar esse mapa para gerar candidatos independentemente dos destinos gold.
- Comparar a consulta completa `Rachel formosa typus Ecclesiæ ex gentibus
  collectæ` com a consulta antiga, reutilizando os embeddings das páginas.
  Essa nova inferência de consulta ainda não foi executada.
- Jev pode verificar a pertinência temática dos candidatos; a identidade da
  referência exige também evidência da numeração e da seção editorial.
