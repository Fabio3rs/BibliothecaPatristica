# PL217: referências de livro/epístola vinculadas a arquivos físicos

**Atualização:** a execução vigente é `data/index_catalog/pl217_epistle_destinations_007/`.
Recuperou 121 itens adicionais: 2.562 com candidato e 449 pendentes. O contexto
limitado à página adjacente acrescentou suporte textual a cinco itens. Veja
[regras dos livros I/II](pl217_books12_recovery.md) e
[balanço da rodada seguinte](../recuperacao/index_destination_recovery_20261106_next.md).
As execuções intermediárias `_004/_005` foram superadas após uma regressão de
herança de livro e não devem ser usadas na consulta.

Relatório histórico da rodada anterior de 2026-11-06:
`data/index_catalog/pl217_epistle_destinations_003/`.

O índice de PL217 declara no arquivo físico 585:
`PRIOR NUMERUS LIBRUM, POSTERIOR EPISTOLAM INDICAT.` O romano identifica livro,
não volume físico; o arábico identifica epístola, não página. A implementação
aplica essa convenção e mantém separados suplemento, registro imperial e apêndices.

Fonte: [OCR da abertura](../../../../teste/PL217/text/76224dcc-209a-487f-a8c4-586ba27380fe-585.txt)
e [fac-símile](../../../../teste/PL217/images/PL217-585.png).

## Ganho mensurado

| Série do índice | Referências interpretadas | Com arquivo de abertura | Sem abertura reconhecida |
| --- | ---: | ---: | ---: |
| Livro/epístola | 2.687 | 2.154 | 533 |
| Suplemento | 185 | 165 | 20 |
| Registro imperial | 131 | 120 | 11 |
| Apêndice de livro | 8 | 2 | 6 |
| **Total** | **3.011** | **2.441** | **570** |

Todas as 3.011 referências do catálogo foram interpretadas sem resíduos. A leitura
mecânica dos destinos em PL214–PL217 produziu 3.511 aberturas candidatas, correspondentes
a 3.361 chaves editoriais distintas. Das referências do índice, 81,07% ganharam pelo
menos um candidato de abertura. Há 2.551 ligações e 104 itens com mais de um arquivo
candidato. As 3.011 fontes do índice ainda correspondem à extração consultada.

Suporte textual entre o verbete e o trecho da abertura:

| Evidência | Itens |
| --- | ---: |
| Correspondência normalizada curta | 849 |
| Correspondência normalizada mais longa | 659 |
| Correspondência fuzzy mais longa | 136 |
| Total com algum suporte pelo incipit | 1.644 |

Há 795 itens com suporte em trechos mais longos. Os 849 curtos continuam úteis,
mas expressões recorrentes como inícios de cartas não estabelecem identidade única.
O rótulo curto considera menos de três palavras ou menos de 16 caracteres normalizados.
Isso é uma heurística de discriminação, não uma estimativa probabilística.

Os 797 itens com abertura e sem suporte textual continuam navegáveis como candidatos
numéricos. Os outros 570 não possuem abertura reconhecida. O resumo registra ambos em
`incipit_methods.not_found=1367`; esse campo não deve ser interpretado como 1.367 erros
lexicais em destinos já localizados.

Somando sem duplicação esta rodada ao banco de heranças `editorial_relations_global_003`:

| Catálogo pesquisável | Após heranças | Após PL217 |
| --- | ---: | ---: |
| Itens com algum destino candidato | 266.609 | **269.050** |
| Itens sem destino | 66.640 | **64.199** |
| Total de itens | 333.249 | 333.249 |

As 2.441 adições de PL217 não se sobrepõem às 14.076 adições da rodada de heranças.
A cobertura combinada é aproximadamente 80,74%. Isso mede disponibilidade de
candidatos, não precisão ou recall de verbetes impressos.

## Implementação

- `tools/indexing/epistle_index_locators.py`: interpreta literalmente os grupos do
  índice e conserva spans, resíduos, séries, livro, epístola e sufixos `bis`/`ter`.
  Herança de contexto ocorre somente dentro da lista fornecida.
- `tools/indexing/epistle_destination_map.py`: reconhece contexto de livro/série e
  abertura de epístola com numeral e rubrica de destinatário. Preserva os cabeçalhos
  que sustentam cada atribuição. Exclui notas, marginais e cabeçalhos de índices/catálogos;
  reconhece transição de série dentro de uma página e interrompe herança em lacunas físicas.
- `tools/indexing/epistle_catalog_recovery.py`: cruza a chave completa
  `(série, livro, epístola, sufixo)`, compara o texto e grava o banco complementar.
- `scripts/recover_pl217_epistle_destinations.py`: CLI de execução.
- `scripts/index_candidate_search.py search`: agora aceita repetir `--relations-db`
  para combinar esta campanha com a recuperação de `ibid.`.

O mapa oferece **páginas de abertura**. Não estende uma epístola automaticamente até
a próxima página ou carta. Cada âncora contém arquivo físico, spans, hash da fonte,
contexto editorial e trecho de abertura limitado à página atual e ao próximo marcador
reconhecido. Um marcador compartilhado, como `CXXI-CXXII`, produz chaves alternativas
com a mesma evidência e advertência explícita.

A comparação textual normaliza caixa, diacríticos e ligaturas. Busca o verbete como
sequência de palavras no segmento de abertura; a coincidência não precisa estar na
primeira linha, pois destinatário, título e data podem preceder o incipit. O fallback
fuzzy compara janelas contíguas de palavras com similaridade mínima 0,88 e fica restrito
a consultas mais longas. Não busca em todo o volume para substituir a referência
numérica. Snippets mostram a vizinhança da coincidência.

O score é heurístico: 40 pela chave editorial, mais 12 para correspondência normalizada
curta, 30 para normalizada mais longa ou 18 para fuzzy. Ausência textual não elimina
o candidato. Nenhum score equivale a certificação.

## Conferência visual e contraexemplo

Foram conferidos origem e destino de quatro exemplos, cobrindo as quatro séries:

| Referência | Destino esperado | Resultado final |
| --- | --- | --- |
| `Gravem dilecti. XV,104` | PL216/314 | Primeiro e único candidato |
| `Contumaciam Joannis. Registr…78` | PL216/548 | Primeiro e único candidato |
| `Contra gravamina. Suppl.121` | PL217/091 | Primeiro e único candidato |
| `Dilecta in Christo. XIV,Append.1` | PL216/271 | Primeiro e único candidato |

Essas são fixtures de desenvolvimento selecionadas, com revisão pelo assistente;
não são amostra humana independente ou estimativa global de Recall@1. Evidências,
imagens, trechos e spans estão em [conferência visual](pl217_destination_evidence.md)
e `tests/fixtures/pl217_destination_visual.json`. A checagem da saída final está em
`visual_fixture_check.json`, no diretório da execução.

Uma quinta checagem foi direcionada a um item sem suporte lexical:
`Cum olim dilectus, VI,57` leva ao arquivo PL215/37, que contém LVII, mas a carta
começa `Fratres et coepiscopos nostros`. O fac-símile do índice confirma VI,57.
Portanto, o destino é coerente com a numeração impressa, mas há contradição textual.
O candidato permanece sinalizado com `no_incipit_support`; não foi corrigido para
VI,89, outra ocorrência que contém o mesmo incipit. A ausência de coincidência pode
ter várias causas e não é automaticamente classificada como contradição pelo script.

Há ainda um título realmente impresso `LIBER SEPTIMUS` em PL215/286, em conflito com
ano VIII, o índice e cabeçalho posterior. Esse caso não foi tratado como simples erro
OCR nem corrigido silenciosamente pelo localizador.

## Pendências delimitadas

Das 570 referências sem abertura reconhecida, 533 são regulares; a maior concentração
é livro I (121), seguida por II (52), XI (42), VIII (36), VII (34), III e XIII (33 cada).
Restam também 20 de suplemento, 11 imperiais e seis de apêndices.

As causas ainda não foram individualmente determinadas. Entre as limitações observadas
estão formatos de marcador não reconhecidos, títulos/cabeçalhos contraditórios,
variantes de série e uma referência do índice a livro XVII. Essas quantidades não
provam ausência das cartas no corpus. Uma região com números saltados não autoriza
preencher o mapa por interpolação.

Próximo trabalho útil: ampliar o reconhecimento de aberturas nos livros com maior
concentração de pendências e comparar as alternativas com o incipit, conservando os
casos conflitantes. As 2.441 referências já recuperadas não precisam esperar essa
investigação para aparecer na consulta.

## Reexecutar

```bash
python scripts/recover_pl217_epistle_destinations.py \
  --catalog data/index_catalog/search_candidates_002/search.sqlite \
  --root . \
  --previous-relations data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --out data/index_catalog/pl217_epistle_destinations_004
```

Use saída nova. `--volume` pode ser repetido para restringir os volumes de destino;
o padrão é PL214, PL215, PL216 e PL217. `--previous-relations` pode ser repetido para
contabilizar a união com campanhas anteriores; não modifica nem incorpora seus bancos.
Depois de corrigir o OCR dos índices, regenerar também o catálogo correspondente para
que a consulta use os novos verbetes/spans. O mapa dos destinos é relido a cada execução.

Artefatos: `openings.jsonl`, `items.csv`, `summary.json`, `report.md` e `relations.sqlite`
(SQLite/WAL). O resumo registra versões dos módulos por SHA256. No banco complementar,
`relations` preserva `item_id` e `group_id` separados; `candidates` mantém todas as
alternativas por item/arquivo e `metadata` guarda a configuração/resumo.

## Consultar os resultados combinados

```bash
python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --relations-db data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --relations-db data/index_catalog/pl217_epistle_destinations_003/relations.sqlite \
  --query 'Gravem dilecti' --limit 5 --candidate-limit 20
```

A consulta mantém o estado anterior, a origem de cada recuperação e os suportes
alternativos. Quando dois bancos fornecem o mesmo arquivo, prefere um registro
navegável, depois o maior score, preservando a outra evidência. Essa regra evita que
um candidato antigo inacessível, embora com score maior, esconda um candidato navegável.

## Validação

```bash
python -m pytest -q tests/test_epistle_catalog_recovery.py \
  tests/test_epistle_index_locators.py tests/test_epistle_destination_map.py \
  tests/test_editorial_relation_recovery.py tests/test_index_candidate_search.py \
  tests/test_index_destination_gaps.py
```

**86 testes passaram**, incluindo separação de séries/sufixos, páginas mistas,
marcadores compartilhados, conservação de spans, integração da busca com vários
bancos, preservação das fontes e ranking com candidato antigo inacessível.

Também foram conferidos os quatro exemplos visuais contra a execução final, a
consulta combinada de `Gravem dilecti` e a consistência das contagens sem duplicação.
Não houve chamada de inferência, atualização canônica ou alteração do OCR.
