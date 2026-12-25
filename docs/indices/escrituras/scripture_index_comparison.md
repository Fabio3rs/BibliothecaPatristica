# Comparação das referências bíblicas dos índices com a extração mecânica

Execução de 2026-11-05: `data/index_entry_parser/scripture_comparison_002/`.
Reutiliza a [pipeline determinística](pipeline_citacoes_biblicas_deterministicas.md)
e seus dados existentes, sem nova inferência nem alteração dos bancos de origem.

## Fontes e populações

- `data/scripture_citations.db`: 712.099 ocorrências OCR, 667.942 grupos,
  295.271 arquivos cadastrados e 407 volumes. Esses são totais do inventário
  armazenado; não demonstram atualidade ou completude do OCR atual.
- `data/alphabetical_indices.db`: 715 referências em
  `alphabetical_scripture_refs`, de PG076, PO015, PO016 e PO022.
- `citation_index_seeds`: 4.026 referências históricas dos payloads de índices,
  em 28 volumes, com 6.375 vínculos previamente calculados. Todas as referências
  apontam para payloads cujo hash ainda corresponde ao registrado. Isso não
  certifica o conteúdo editorial desses payloads.

As duas populações de referências de índices não devem ser somadas. O banco
alfabético atual e o conjunto de payloads históricos têm cobertura diferente.

## Conjunto atual

| Resultado | Referências |
| --- | ---: |
| Algum candidato OCR com hash e span ainda válidos | 434 |
| Nenhum candidato na comparação com a varredura armazenada | 278 |
| Somente evidência desatualizada ou inválida | 3 |
| Total | 715 |

Dentro das 434, **381** têm alguma correspondência da referência normalizada
completa; **332** têm alguma coincidência numérica com a página editorial
vinculada ao registro bíblico. Essas duas contagens se sobrepõem e não significam
destinos certificados. Correspondências apenas de capítulo ou do início de um
intervalo são explicitamente separadas.

| Volume | Com candidato atual | Sem candidato | Só evidência desatualizada/inválida |
| --- | ---: | ---: | ---: |
| PG076 | 1 | 0 | 0 |
| PO015 | 231 | 80 | 3 |
| PO016 | 146 | 112 | 0 |
| PO022 | 56 | 86 | 0 |

Exemplo: `PO015:entry:bib:0001`, Gênesis I,1, aponta para `32, 4` como referência
material. A extração mecânica registra `Gen. I, 1` no arquivo físico **210**,
com hipótese editorial **32** e span atual válido. O número 4 permanece no
registro material original; a comparação não o transforma em página.

## Vínculos históricos

Rechecagem dos 6.375 vínculos existentes, sem recalcular os que nunca existiram:

- 6.234 vínculos têm evidência textual atual válida e passam pelos filtros;
- 136 têm OCR alterado ou evidência inválida;
- 5 não passam pelos critérios de validade/normalização.

Agrupando pelas 4.026 referências históricas: 1.796 têm algum candidato atual;
83 têm somente vínculos rejeitados/desatualizados; 2.147 não tinham vínculos.
Os scores históricos de 0,82/0,99 são heurísticas, não probabilidades verificadas.
As antigas associações de página não foram revalidadas: o construtor histórico
agrupa páginas por entrada, enquanto a comparação atual exige ligação explícita
por `scripture_ref_order`. Isso evita transferir automaticamente destinos entre
referências bíblicas diferentes da mesma entrada.

## Números de nota confundidos com paginação

O detector mecânico já separa `note_call` da citação bíblica:

| Fonte física | Citação OCR | Chamada de nota |
| --- | --- | ---: |
| PL112/441 | `Isa. xx, 41` | 14 |
| PL112/444 | `Marc. x, 39` | 14 |

Em ambos, o hash e o span do grupo continuam válidos. Isso confirma que o
detector bíblico oferece evidência adicional para rever os candidatos do
rastreio genérico que usaram 14 como possível página. Não confirma que todos os
dígitos da própria citação tenham sido corretamente lidos do fac-símile.

Os 58 grupos dessas duas páginas estão preservados em `inspected_pages.json`,
com caminho, hash, bloco, offsets, texto e regra. Os offsets são relativos ao
**texto visível do bloco**, conforme o extrator original; não são offsets do
XML inteiro. Uma integração futura com o rastreio de cabeçalhos precisa alinhar
esses sistemas de coordenadas antes de rejeitar ocorrências automaticamente.

## Implementação e execução

```bash
python scripts/compare_index_scripture_citations.py \
  --inspect-page PL112:441 --inspect-page PL112:444 \
  --out data/index_entry_parser/scripture_comparison_003
```

`--volume PO015` limita o conjunto atual; a auditoria histórica continua global.
`--index-db` e `--citation-db` permitem escolher outras bases. Use diretório novo.

O script abre ambos os bancos com `mode=ro`, `query_only=ON` e transação de
leitura. Grava somente `comparison.sqlite` (WAL), `comparisons.jsonl`,
`historical_links.jsonl`, `inspected_pages.json`, `by_volume.csv`, `config.json`,
`summary.json` e `report.md` no diretório experimental. Todos os candidatos
permanecem disponíveis; não escolhe arbitrariamente um arquivo entre vários.

Reutiliza `parse_ocr_xml_page` e `normalize_visible_text` para validar spans;
não duplica o detector de citações. A comparação usa as chaves canônicas já
gravadas, preservando os livros, referências e snippets originais. Foram
executados **51 testes focados**, incluindo isolamento dos bancos, mudança de
hash, offsets por bloco, exclusão das próprias páginas de índice, múltiplos
destinos, intervalos e vínculos históricos.

## Limitações e próximo uso

O casamento é ancorado no início da referência: não cobre todas as relações
de inclusão entre intervalos, perícopes ou citações implícitas. Ausência de
resultado não prova omissão do índice nem ausência da passagem. A classificação
das páginas de índice depende dos cadastros disponíveis e pode ser incompleta.

A versão da extração alfabética não é certificada por um hash de origem nesta
consulta; registra-se o hash atual da fonte quando disponível. A coincidência
numérica editorial mantém `namespace_verified=false`. A mesma citação bíblica
pode ocorrer em várias obras, notas ou passagens do volume.

O próximo aproveitamento é cruzar esses candidatos com os **mapas editoriais
documentados**, preservando todas as páginas compatíveis, e aproveitar
`note_call` como evidência para separar notas de paginação no rastreio genérico.
Nada nesta execução altera resolvedores ou promove registros à produção.
