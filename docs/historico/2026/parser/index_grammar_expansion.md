# Ampliação mecânica das gramáticas — 2026-11-07

Três tarefas paralelas produziram parsers Python, regressões, planos de seções
e documentação das convenções. As gramáticas preservam texto literal, offsets,
listas e evidências de herança. Nenhuma usa inferência paga ou modifica OCR.

| Família | Seção física | Registros extraídos | Acrescentados ao catálogo |
| --- | --- | ---: | ---: |
| PG091, léxico grego com número e letra minúscula | 822–829 | 1.509 | 1.509 |
| PL005, três índices de Arnóbio, livro/capítulo | 652–664 | 2.728 | 2.475 |
| PG122, cláusulas analíticas de Cedreno | 767–784 | 3.909 | 631 |
| Total | 39 arquivos, cinco seções | 8.146 | 4.615 |

São ocorrências extraídas, incluindo cláusulas e digitalizações repetidas;
não equivalem a verbetes históricos únicos ou entradas certificadas. Todas
possuem referência literal. PG091 repete as páginas impressas nos pares físicos
824/826 e 825/827, conferidos nos fac-símiles; o contexto e as flags preservam
essa informação sem eliminar as fontes.

## Convenções e evidência

- [PG091](../../../indices/recuperacao/lexical_letter_index_grammar.md): o aviso no arquivo 821 remete aos
  fólios do livro Gudiano. Número/letra não significa coluna PG.
- [PL005](../../../indices/recuperacao/roman_pair_index_grammar.md): o aviso no arquivo 652 diz que o número
  maior indica livro e o menor, capítulo. O índice termina dentro de 664 antes
  do corpo da PRÆFATIO, apesar do cabeçalho já anunciar a próxima seção.
- [PG122](../../../indices/recuperacao/analytic_inherited_index_grammar.md): a abertura 767 remete a números
  maiores inseridos no texto. I/II e os arábicos conservam esse namespace.

Os limites, trechos de abertura/fechamento e avisos estão nos três planos
versionáveis em `docs/fixtures/index_rebuild/`. Não dependem dos IDs do catálogo
para reconstruir a extração. OCR corrigido é relido; hashes registram a versão
e não bloqueiam a execução. Se uma citação usada como limite mudar, o runner
informa a divergência para atualizar o plano em vez de escolher outro trecho.

## Reconstrução e integração

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pg091_lexical_sections.json \
  --plan docs/fixtures/index_rebuild/pl005_roman_pair_sections.json \
  --plan docs/fixtures/index_rebuild/pg122_analytic_sections.json \
  --workers 20 --out data/index_catalog/grammar_rebuild_NEW
```

Esse comando funciona sem catálogo anterior. Para preparar uma incorporação
aditiva, selecionar **depois de extrair as seções completas**, preservando o
contexto anterior de `ibid.`:

```bash
python scripts/select_missing_index_pages.py \
  --extraction data/index_catalog/grammar_rebuild_NEW/extraction/search.sqlite \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/grammar_rebuild_NEW/supplement

python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/grammar_rebuild_NEW/supplement/search.sqlite

python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

O seletor abre extração e catálogo somente para leitura. Examina arquivo físico,
não apenas volume: um volume representado pode ter páginas faltantes. A saída
tem SQLite/WAL, FTS5 e decisões por fonte. Fontes já representadas, inclusive
sob outro caminho para a mesma página física, ficam no staging para reconciliação.
A integração é uma operação separada, somente no catálogo experimental.

Na execução `data/index_catalog/grammar_expansion_20261107_002/`, foram
adicionados 4.615 registros de 23 arquivos. Outros 3.531 registros de 16 arquivos
já representados ficaram na extração completa, sem duplicação automática.
PG122/770–784 e PL005/663 são os arquivos adiados para reconciliação.

## Medição e validação

O replay de um worker, sem catálogo, reproduziu exatamente os registros e a
auditoria da execução com 20 workers: hash lógico de todos os itens
`972809fa6565f29614534d16ae4f185c533b635b52e429252de8eb788481d6cc`.
Zero propostas com spans inválidos e zero caracteres com sobreposição de
entradas. Foram contabilizados 259.543 caracteres de corpo: 226.874 consumidos
por candidatos e 32.669 residuais, incluindo espaços e material editorial.
Restam 45 ocorrências numéricas residuais. Isso mede conservação do OCR
selecionado, não recall de verbetes impressos ou precisão da interpretação.

O catálogo passa de 386.436 para **391.051 registros em 273 volumes**. Permanecem
351.205 registros com candidatos físicos e 902.445 ligações; os pendentes passam
de 35.231 para **39.846**. A cobertura de candidatos cai de 90,88% para 89,81%
porque o denominador cresceu: esta etapa amplia extração, não localização.

`validation.json` guarda o replay; `integration.json`, as contagens e verificação
de preservação dos registros e links antigos. A segunda incorporação do mesmo
suplemento adiciona zero registros. `source_decisions.json` permite conferir
cada página adicionada ou adiada. Os arquivos da primeira execução `_001`
precedem os últimos ajustes e não são a saída selecionada.

## Próximos usos delimitados

As gramáticas podem atender outras seções com a mesma assinatura, mas a
semântica da numeração vem da abertura de cada seção. PL218–PL221 compartilham
parte da sintaxe romana, porém incluem autores, datas e outros namespaces;
não recebem automaticamente a convenção de Cedreno. O próximo ganho requer
planos próprios e reutilização dos lexers, além da reconciliação por ocorrência
das páginas já representadas. A localização dos novos registros deve consultar
livro/capítulo, fólios Gudianos e números internos, respectivamente.
