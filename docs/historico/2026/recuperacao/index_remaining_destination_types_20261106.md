# Tipos dos 62.075 itens sem destino candidato

Investigação posterior dos cinco exemplos de numeração: veja
[convenções, leituras visuais e destinos propostos](index_numbering_five_cases_20261106.md).
Ela confirma localizadores internos/compostos e identifica divergências numéricas
do OCR em PL074, PL079 e PL221. As hipóteses abaixo registram o diagnóstico inicial;
as propostas posteriores ainda não foram incorporadas às contagens globais.

Auditoria da combinação vigente: catálogo `search_candidates_002`, recuperação
editorial `editorial_relations_global_003`, epístolas `pl217_epistle_destinations_007`
e cronologia `pl027_chronicle_destinations_005`. Resultado reproduzível em
`data/index_catalog/destination_gap_audit_combined_002/`.

## O que foi contado

São **62.075 interpretações pesquisáveis de referências**, em **217 volumes/partes**:
39.352 PL, 22.210 PG e 513 PO. Não são necessariamente 62.075 verbetes independentes.
Elas pertencem a 56.795 grupos da extração; 9.688 desses grupos têm outro item com
destino. Restam **47.107 grupos sem nenhum destino**. Ao todo, 12.696 itens pendentes
compartilham grupo com alguma interpretação que tem candidato. Isso não autoriza
copiar o destino de outra referência do grupo.

A auditoria removeu por ID as 18.641 interpretações recuperadas pelas três camadas
dos 80.716 itens source-only do catálogo original. Candidatos não navegáveis não
removem pendências. Resultados de recuperação por grupo só explicam uma referência
quando a notação literal corresponde; não são confundidos com resultados por item.

## Causas registradas, sem sobreposição

| Grupo | Itens | % |
| --- | ---: | ---: |
| Numeração sem candidato no mapa genérico | 45.842 | 73,85 |
| Heranças e qualificadores tentados, ainda sem destino | 6.180 | 9,96 |
| Notações sem recuperação aplicável registrada | 4.747 | 7,65 |
| Mapas especializados, limites e contexto pendentes | 2.603 | 4,19 |
| Fonte ou spans desatualizados | 1.801 | 2,90 |
| Séries editoriais sem mapa | 902 | 1,45 |
| **Total** | **62.075** | **100,00** |

Essas são classes do ponto em que o processamento parou, não causas editoriais
confirmadas para cada ocorrência. O inventário de cabeçalhos é o já salvo pela
campanha global; sua ausência não prova ausência do número no OCR ou no impresso.

### Numeração: 45.842

Em **44.414** o número não aparece no inventário literal consultado; em **1.428**
aparece somente em arquivos selecionados como fontes de índice. As possíveis
explicações incluem outra edição, numeração interna de obra, referência a outro
tomo, leitura OCR e limitações do detector. Páginas mistas podem ter sido excluídas
como fonte de índice mesmo contendo outro material. Não classificar tudo como OCR
ausente nem transformar automaticamente a coincidência de número em destino.

O status original `no_header_coincidence` estava em 46.094 itens restantes. Destes,
252 são anos de PL027 agora explicitamente diagnosticados pelo mapa cronológico;
por isso a classe genérica atual é 45.842, não 46.094.

### Heranças e qualificadores: 6.180

- 2.544: antecedente identificado, mas ele próprio sem destino.
- 2.250: localizador ou marcação interveniente entre referência e antecedente.
- 224: fronteira de bloco/seção; 177: antecedente distante; 158: nenhum antecedente local.
- 725: número inicial de referência qualificada reconhecido, sem destino físico.
- 50: exige mapa especializado; 46: lista ainda não interpretada.
- Seis: combinação de razões ou possível cabeçalho de seção.

Há **5.359** pendências relacionadas à herança nessa enumeração. Resolver os mapas
dos antecedentes pode beneficiar várias ocorrências; isso precisa ser medido por ID,
sem somar antecipadamente toda a cadeia como ganho.

### Notações: 4.747

São 3.371 combinações romano + arábico, 780 números simples pendentes no perfil,
219 outras formas, 210 subdivisões por letra, 43 subscritos, 43 notas, 42 intervalos,
22 qualificadores de continuação e 17 zeros/números com zero inicial.

Romano + arábico não significa universalmente tomo + página: pode ser livro/carta,
salmo/versículo, tomo/coluna, capítulo/parágrafo. A classe indica a forma, não decide
a semântica. PL003 concentra 1.502 e PG046 1.139 desses 3.371 casos. Há gramáticas e
convenções documentadas para essas famílias; nesta combinação não há recuperação
aplicável registrada que produza candidatos para esses itens.

### Mapas específicos e fontes

Dos 2.603 casos de mapa/contexto, 1.795 não têm limites suficientes no perfil, 449
são cartas de PL217 sem abertura reconhecida, 252 são anos de PL027 sem tabela
mapeada e 107 têm outras pendências de marcador, contexto ou continuação.
PG104 responde por 1.132 dos 1.795 limites insuficientes, PG110 por 249.

As séries sem mapa são **899 itens Leo e três Cedrenus**, em PG110.

A causa principal de fonte/span está em 1.801 itens: 1.570 diagnosticados na fonte
e 231 no recuperador editorial. O motivo antigo ainda marca 1.811 itens, pois dez
receberam outro diagnóstico principal nesta classificação. Foram consultados os
mesmos 16 arquivos associados à divergência de fonte. Isso sugere renovar derivados
e alinhamentos, não sobrescrever OCR nem exigir identidade de hash de imagem.

## Forma literal das referências

Esta classificação é independente da tabela de causas acima:

| Forma | Itens |
| --- | ---: |
| Número simples ou lista numérica simples | 49.302 |
| `ibid.` isolado | 5.313 |
| Romano + arábico | 3.879 |
| Número com subdivisão por letra | 1.364 |
| Outras formas | 893 |
| Qualificador `seq.`/`seqq.` | 860 |
| Intervalo numérico | 157 |
| `ibid.` misto | 150 |
| Subscrito | 71 |
| Nota | 44 |
| Zero/prefixo zero | 17 |
| Suplemento | 15 |
| Registro | 10 |

## Concentração e exemplos consultados

| Volume | Pendentes | Maior concentração observada |
| --- | ---: | --- |
| PL015 | 2.402 | 2.373 sem marcador literal no inventário |
| PL058 | 2.139 | 1.739 sem marcador; 344 somente em fontes de índice |
| PL003 | 1.766 | 1.502 romano + arábico |
| PL221 | 1.462 | 1.140 sem marcador; referências entre tomos no contexto |
| PL010 | 1.457 | 678 sem marcador; 578 números pendentes no perfil |
| PG046 | 1.433 | 1.139 romano + arábico; 187 subdivisões |
| PG110 | 1.366 | 902 Leo/Cedrenus; 249 limites insuficientes |
| PL074 | 1.366 | 1.239 sem marcador literal |
| PL079 | 1.318 | 1.026 sem marcador; 249 antecedentes sem destino |
| PL084 | 1.255 | 1.187 sem marcador literal |

Esses dez volumes concentram 15.964 itens, **25,72%**, não a maioria da fila.

Foram lidos trechos do OCR de uma amostra com seed20261106 dos cinco volumes
PL015, PL058, PL074, PL079 e PL221, além dos relatórios de convenções anteriores.
Não houve nova conferência visual nesta auditoria.

- [PL015/552](../../../../teste/PL015/text/00147bd1-9b19-49c9-8195-f9beb666a21a-552.txt):
  `Omnis qui se exaltat ... offendit, 1005,36`. O item guarda1005, mas a fonte traz
  o par1005,36. A relação entre componentes precisa da convenção da seção; não
  assumir que sejam necessariamente página e linha.
- [PL221/635](../../../../teste/PL221/text/289941a0-4ad4-449e-bd87-4c9d9695d75d-635.txt):
  `RAYNALDUS I ... Notitia historica, CL,1381. Raynaldi epistolae,1388`.
  O contexto aponta para herança de tomoCL; procurar1388 apenas emPL221 ignora
  essa indicação. Esta leitura propõe estudar a relação comPL150, não certifica
  automaticamente o arquivo de destino nem todos os itens do volume.
- [PL079/729](../../../../teste/PL079/text/7974be54-0ac2-4a55-90e7-9ef104707237-729.txt):
  `Per dexteram vita æterna figuratur,502,417,455,551`. Há referências múltiplas
  legítimas; um item sem destino não implica que o verbete inteiro esteja sem links.
- PL058 possui mapas experimentais de Victor/Gennadius fora das três camadas desta
  consulta. Ver [campanha por seção](../../../indices/recuperacao/section_numbering_map_campaign.md). Os resultados
  precisam ser reconciliados por ocorrência, fonte e intervalo. Não somei os números
  desses pilotos aos novos destinos, nem medi aqui quantos coincidem com esta fila.

## O que fazer com o diagnóstico

O maior conjunto ainda não chegou a uma comparação lexical sobre candidatos físicos.
Não há evidência para chamar os 62.075 casos de falhas semânticas ou prometer que
embeddings resolvam todos. Há também 9.190 itens com flag de números anteriores ao
grupo e 44.470 com associação ao verbete não verificada; são alertas não exclusivos,
não contagens de erros confirmados nem novos bloqueios de consulta.

Prioridades sugeridas pelo inventário:

1. Reconciliar os mapas de seção já existentes, começando por PL058, com a fila
   atual. Medir ganho por ocorrência, evitando criar outra investigação duplicada.
2. Aplicar contexto de tomo/série às famílias PL221/PL218 e aos formatos já
   documentados em PL003/PG046. Conferir as legendas dos índices antes de ampliar.
3. Investigar a convenção dos pares em PL015, que tem a maior concentração individual.
4. Renovar os derivados das fontes alteradas e reexecutar heranças sobre os novos
   antecedentes; não começar por uma nova inferência OCR de todo o corpus.
5. Usar recuperação lexical/vetorial para ordenar ou ampliar alternativas onde os
   mapas editoriais continuarem insuficientes. Um candidato útil pode ser apresentado
   com incerteza, sem aguardar certificação canônica.

## Reexecutar

```bash
python scripts/audit_index_destination_gaps.py \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --relations-db data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --relations-db data/index_catalog/pl217_epistle_destinations_007/relations.sqlite \
  --relations-db data/index_catalog/pl027_chronicle_destinations_005/relations.sqlite \
  --seed 20261106 --sample-size 5 \
  --out data/index_catalog/destination_gap_audit_combined_next
```

O auditor abre os bancos somente para leitura, reutiliza inventários salvos e lê
pontualmente fontes com diagnóstico de divergência. Não varre novamente288mil OCRs.
`items.jsonl` contém cada item, estágio, causa, evidência de recuperação e proveniência;
`samples.json` contém amostras por causa; `by_volume_cause.csv` contém o cruzamento;
`summary.json` e `report.md` resumem a execução.

Validação: **22 testes passaram**, incluindo remoção por item navegável, deduplicação
de camadas repetidas, distinção entre grupo e interpretação, rejeição de camada de
outro catálogo e preservação dos bancos/fontes. Esta rodada é diagnóstico: nenhuma
nova associação foi adicionada e nenhuma chamada de inferência foi executada.
