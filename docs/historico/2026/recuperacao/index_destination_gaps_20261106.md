# Diagnóstico dos itens sem destino — 2026-11-06

**Atualização:** a [auditoria da combinação vigente](index_remaining_destination_types_20261106.md)
classifica os **62.075 itens restantes**, descontando as camadas de recuperação.
O documento abaixo preserva o baseline de80.716, anterior a essas camadas.

Auditoria reproduzível do catálogo `data/index_catalog/search_candidates_002/search.sqlite`,
usando os inventários já gravados em `data/index_entry_parser/global_targets_20261106_004`.
Resultados: `data/index_catalog/destination_gap_audit_002/`.

Continuação implementada: [recuperação de herança editorial e âncoras qualificadas](../parser/index_editorial_relation_recovery.md),
com banco complementar consultável e comparação antes/depois. Os números abaixo são
o baseline anterior a essa recuperação.

## Unidade de contagem

O catálogo contém 333.249 itens pesquisáveis: 252.533 com destinos candidatos e
80.716 somente com a fonte do índice. Esses itens são interpretações de referências,
não uma contagem de verbetes impressos únicos.

Os 80.716 itens pertencem a 75.307 grupos; 9.695 desses grupos também têm algum item
com destino. Portanto, **65.612 grupos não têm nenhum destino candidato**. Um destino
em outro item do grupo não resolve necessariamente a referência pendente.

## Causas observadas

| Causa | Itens | Interpretação |
| --- | ---: | --- |
| Número ausente do inventário literal de cabeçalhos/rodapés | 46.659 | Não prova ausência da página ou do texto. Pode ser outra unidade editorial, outra edição ou marcador não reconhecido. |
| Número encontrado somente nos arquivos selecionados como fontes de índice | 1.438 | Esses arquivos são excluídos do mapa genérico de destinos; revisar páginas mistas e autorreferências antes de relaxar essa exclusão. |
| Notação/contexto ainda não interpretado | 28.004 | O rótulo anterior de segmentação mistura convenções legítimas e possíveis erros de extração. |
| Texto-fonte alterado desde a extração | 1.811 | 16 arquivos em seis volumes; requer atualizar extração/alinhamento, sem inferir que a imagem mudou ou que falta OCR. |
| Limites do mapa especializado insuficientes | 1.795 | A regra especializada ainda não sustenta o destino. |
| Série editorial sem mapa | 902 | 899 interpretações Leo e três Cedrenus; não necessariamente referências independentes. |
| Demais causas | 107 | 42 marcadores de página, 41 cabeçalhos literais, 14 contextos, oito ambiguidades e duas continuações. |
| **Total** | **80.716** | |

Os 28.004 casos de notação se repartem em:

| Forma observada | Itens |
| --- | ---: |
| `ibid.` isolado | 13.478 |
| `ibid.` com outros elementos | 1.168 |
| Romano + arábico | 6.058 |
| Qualificador de continuação (`seq.`, `seqq.` etc.) | 4.743 |
| Intervalos numéricos | 921 |
| Número simples ainda pendente no perfil | 780 |
| Outras formas | 227 |
| Subdivisão por letra | 210 |
| Suplemento | 185 |
| Registro | 131 |
| Detalhe subscrito | 43 |
| Nota | 43 |
| Zero ou número com zero inicial | 17 |

As categorias são exclusivas por precedência de reconhecimento; não são um diagnóstico
semântico nem uma promessa de recuperação. Por exemplo, uma referência romana com
qualificador aparece na classe romano + arábico. O auditor preserva `ref_raw`, flags,
proveniência e interpretação original para revisão.

## Convenções conferidas nas aberturas

### PL217: livro e epístola, não paginação

Fonte: [OCR físico 585](../../../../teste/PL217/text/76224dcc-209a-487f-a8c4-586ba27380fe-585.txt),
[fac-símile físico 585](../../../../teste/PL217/images/PL217-585.png). Conferência visual pelo
assistente nesta rodada, sem certificação humana independente.

O título é `INDEX EPISTOLARUM INNOCENTII III SECUNDUM LITTERAM INITIALEM ORDINATUS`.
A instrução impressa é:

> PRIOR NUMERUS LIBRUM, POSTERIOR EPISTOLAM INDICAT.

Logo, `XV, 104` significa livro XV, epístola 104. A fonte também contém `Suppl. 35` e
outras séries que precisam continuar distintas. Os 3.011 itens sem destino em PL217
pedem um mapa **obra/série → livro → epístola → arquivo físico**, aproveitando a extração
já estruturada. Interpretar o romano como tomo físico ou o arábico como página perde
o significado declarado. A abertura não fornece, sozinha, os arquivos de destino.

### PL027: numeração cronológica e continuação em outro tomo

Fonte: [OCR físico 582](../../../../teste/PL027/text/83f9d54b-52f6-497d-9156-2f1f12cdac64-582.txt),
[fac-símile físico 582](../../../../teste/PL027/images/PL027-582.png), colunas impressas 1155–1156.
Conferência visual pelo assistente nesta rodada, incluindo a nota inferior.

O título identifica `INDEX IN CHRONICON EUSEBIO-HIERONYMIANUM`; o subtítulo declara
`ad numerum Eusebianum`. A nota explica `Id est Abrahamiticum`, menciona o término
da série abraâmica em 2015 e o início da série a partir de Cristo. Assim, números como
os preservados nas entradas não devem ser procurados indiscriminadamente nos
cabeçalhos de paginação.

A mesma nota remete parte do material à continuação de Próspero. Há uma divergência
relevante: **o OCR disponível registra `tomo II`, enquanto a leitura visual do impresso
é `tomo LI`**. A fonte foi preservada; esta observação não cria automaticamente um link
para PL051 nem aplica uma subtração cronológica universal. É necessário verificar a
série efetiva e suas correspondências nos destinos.

PL027 tem 2.322 itens sem destino; 2.255 traziam `no_header_coincidence`. Essa abertura
oferece uma explicação editorial concreta para investigar o conjunto, sem declarar
que todos os itens já estejam corretamente segmentados ou interpretados.

### Outras famílias com evidência existente

- PL003: a abertura do índice físico 807 distingue tomo romano, coluna arábica e
  letra de subdivisão. Evidência e origem em [convenções editoriais](../../../indices/extracao/index_editorial_conventions.md).
  Há 1.656 itens `notation_pending`; reutilizar gramática não dispensa mapear a série.
- PG046: a gramática especializada de tomos/colunas já existe, mas os 1.437 itens na
  categoria ampla de segmentação não passam a ter destino apenas por serem estruturados.
- PL015: pares como `131,17` aparecem no OCR examinado. Nesta rodada não foi confirmada
  visualmente sua legenda: não assumir que o segundo componente seja linha ou parágrafo.
- PG069: o perfil `pg069_internal_anchored_pilot.json` cobre destinos físicos 80–210.
  A ausência de cobertura fora desse intervalo pode ser limitação do piloto.
- PL010: o perfil global cobre fontes 481–489; há referências de outras páginas com
  contexto de tomo ainda fora dessa aplicação especializada.

## Ordem sugerida de recuperação

1. **Qualificadores e intervalos:** recuperar pelo menos candidatos para o início
   explícito, conservando `seq.`, extremos e detalhes. Não inventar extensão final.
2. **Herança de `ibid.`:** restringir ao contexto da entrada, coluna e seção; manter
   alternativas quando a segmentação não sustentar um antecedente único. Os 14.646
   itens dessa família são potencial de investigação, não ganho garantido.
3. **Mapas declarados nas aberturas:** PL217 por livro/epístola e PL027 por cronologia;
   aproveitar as gramáticas de PL003/PG046 com mapas editoriais correspondentes.
4. **Atualização pontual:** reextrair/realinhar os 16 arquivos cujo OCR mudou. Isso
   atualiza derivados; não exige sobrescrever OCR nem reprocessar imagens.
5. **Ampliar mapas especializados:** distinguir limites de piloto, séries não mapeadas
   e números genuinamente ausentes dos marcadores reconhecidos.

Embeddings/Jev podem ordenar alternativas restantes. Ausência de destino nesta fila
não é, em geral, evidência de incompatibilidade lexical: muitos itens ainda não têm
um conjunto físico sobre o qual executar essa comparação. Os candidatos úteis devem
continuar pesquisáveis com incerteza explícita; estas classes não criam novos bloqueios
de publicação ou regras de certificação.

## Reprodução, artefatos e limites

```bash
python scripts/audit_index_destination_gaps.py \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --seed 20261106 --sample-size 4 \
  --out data/index_catalog/destination_gap_audit_003
```

Use uma pasta de saída nova. `items.jsonl` lista todos os itens com causa, referência,
fonte, spans e evidências; `samples.json` fornece amostra por causa com seed fixo;
`by_volume_cause.csv` permite priorização; `summary.json` contém contagens e as 16 fontes
alteradas; `report.md` traz a tabela mecânica completa.

O script abre SQLite somente para leitura em uma transação, reutiliza os inventários
salvos e lê pontualmente os arquivos com fonte desatualizada. Não relê todo o corpus,
não chama APIs e não modifica OCR, catálogo ou banco canônico. Para reproduzir
exatamente os resultados, preservar também as fontes e inventários consultados.

Validação: `pytest -q tests/test_index_destination_gaps.py tests/test_index_candidate_search.py`
— **20 testes passaram**. Os testes incluem classificação de notação, distinção entre
marcador ausente e marcador filtrado, fonte alterada, outro destino no mesmo grupo e
preservação do banco e do OCR.

Esta execução explica pendências; **não recuperou novos destinos**. As duas conferências
visuais estabelecem convenções pontuais, não precisão/recall global ou certificação
dos milhares de registros das respectivas seções.
