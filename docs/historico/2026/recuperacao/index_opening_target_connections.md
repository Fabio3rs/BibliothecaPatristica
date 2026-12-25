# Gramáticas de abertura conectadas aos arquivos físicos

Execução de 2026-11-07: `data/index_catalog/opening_connections_20261107_001`.
Catálogo ativo: `data/index_catalog/consolidated_search_20261106_001/search.sqlite`.
Tudo é experimental: os links são candidatos pesquisáveis, não certificações.
Nenhum OCR ou banco canônico foi alterado; nenhuma API foi chamada.

## Rotas editoriais

- **Bibliotheca, PG104/777–805:** interpreta números internos com `a/b`,
  usando os marcadores latinos da obra em PG103/28–798 e PG104/10–196.
  Reutiliza `literal_target_links.py` e seu perfil documentado. Conserva
  alternativas quando há vários arquivos com o mesmo marcador; marcadores
  observados sem apoio de sequência recebem menor score e aviso explícito.
- **Syntagma, PG104/806–809:** interpreta outra sequência interna, independente
  dos cabeçalhos Migne. Procura números sem pontuação nos blocos latinos do
  texto principal de PG104/240–527, interrompendo a busca em `NOMOCANON`
  dentro de 527. Uma sequência monotônica com sete âncoras, ou uma leitura
  visual documentada, sustenta o marcador. Os rótulos de cânones como `49.`
  não entram nessa gramática. Duplicações e erros de OCR ainda são possíveis.
- **Incipits de epístolas, PL217/585–600:** liga livro/epístola às aberturas
  de PL214–PL217, separando registros, suplemento, registro imperial e
  apêndice. Herança de números só ocorre dentro do mesmo grupo literal.
  Reutiliza o mapa de epístolas e o ranking lexical do incipit. Não confunde
  os quatro tomos bibliográficos com os livros citados pelo índice.

No Syntagma, foram vistos os fac-símiles `teste/PG104/images/PG104-240.png`
e `teste/PG104/images/PG104-526.png`: os números internos em destaque são
1/2 e 478/479, respectivamente. As citações literais e as páginas estão em
`docs/fixtures/index_rebuild/connect_opening_grammars.json`. Os números
intermediários são hipóteses mecânicas, não leituras visualmente certificadas.
A ausência de correspondência temática não é convertida em confirmação.

## Reconciliação e ganho

O executor reextrai as 49 páginas a partir do OCR atual. Compara arquivo,
span literal e proprietário com os registros anteriores. Quando um grupo
novo corresponde a vários registros antigos, cada registro recebe apenas
os localizadores contidos no próprio span. Não distribui a lista inteira a
todos eles. Sete conflitos de proprietário do Syntagma ficam preservados
na tabela `reconciliation`, sem duplicar ou substituir registros antigos.
As onze junções históricas de PL217 permanecem intactas.

| Seção | Grupos extraídos | Novos itens | Novos com arquivos candidatos |
| --- | ---: | ---: | ---: |
| PG104/Bibliotheca | 4.214 | 1.007 | 726 |
| PG104/Syntagma | 377 | 104 | 86 |
| PL217/incipits | 3.648 | 648 | 537 |
| Total | 8.239 | 1.759 | 1.349 |

Os 648 novos registros de PL217 vêm de 585 (156), 586 (238) e 598 (254).
Não houve outro registro antigo sem destino que passasse a ter candidato
nesta etapa: o aumento de cobertura absoluta veio dos novos registros.
Foram acrescentados **3.890 pares item/arquivo** ao catálogo, incluindo
alternativas para itens anteriormente localizados.

| Catálogo global | Antes | Depois |
| --- | ---: | ---: |
| Itens | 378.043 | 379.802 |
| Com candidatos navegáveis | 343.387 | 344.736 |
| Sem candidatos | 34.656 | 35.066 |
| Pares item/arquivo | 884.746 | 888.636 |

Os 410 pendentes adicionais são material novo recuperado. O denominador
aumentou; cobertura percentual caiu de 90,83% para 90,77%. Não é uma queda
de conservação nem uma medida de precisão. A verificação global encontrou
zero itens/pares anteriores perdidos e zero arquivos candidatos inexistentes.
A repetição da aplicação gerou zero itens e zero links adicionais.

## Tipo e título da seção de origem

Foi encontrada uma lacuna: `source` e `source_span` estavam presentes em todos
os itens, mas nem sempre a seção editorial era materializada no catálogo.
Além disso, `title_raw` em certos registros descreve uma obra catalogada,
não o título do índice de origem. A auditoria não confunde esses conceitos.

As tabelas experimentais `editorial_sections` e `item_editorial_sections`
agora preservam a ligação por ocorrência de **8.758 itens** às três aberturas.
O número supera os 8.239 grupos porque há grupos anteriormente divididos
em vários registros. As evidências têm origem/versionamento por campanha.

| Seção | Tipo | Título impresso |
| --- | --- | --- |
| PG104/Bibliotheca | `subject_and_word_index` | INDEX RERUM ET VERBORUM MEMORABILIUM QUÆ IN PHOTII BIBLIOTHECA REPERIUNTUR. |
| PG104/Syntagma | `thematic_index` | INDEX ANALYTICUS RERUM NOTABILIORUM QUÆ IN SYNTAGMATE INVENIUNTUR. |
| PL217/epístolas | `incipit_index` | INDEX EPISTOLARUM INNOCENTII III |

O tipo do índice, o material/obra indexado e o título literal são distintos.
Assim, “nomes dos mártires” pode ser um título de índice onomástico, enquanto
“homilias” pode identificar o material de um catálogo ou índice de incipits.
A classificação deve vir da abertura e da região, não do nome de um verbete.
O título, seu span, arquivo, hash e explicação da notação ficam em `evidence_json`.

Auditoria global após a conexão:

- 40.113 itens têm tipo de região nos metadados legados; 20.063 destes são
  apenas `index_unspecified`.
- 20.050 têm tipo específico legado; outros 8.758 estão agora vinculados às
  três aberturas, totalizando **28.808 com tipo específico disponível**.
- **350.994 ainda não têm tipo específico conectado no catálogo ativo**.
  Isso não significa que suas aberturas estejam ausentes do corpus ou das
  campanhas anteriores. Falta reconciliar/materializar essa informação.

O próximo ganho de metadados é conectar as regiões e títulos já extraídos
ao restante do catálogo, preservando páginas mistas e títulos concorrentes.
Não é necessário bloquear a pesquisa ou a navegação enquanto isso estiver pendente.

## Reprodução

```bash
python scripts/connect_index_opening_grammars.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --workers 4 \
  --out data/index_catalog/opening_connections_nova_execucao \
  --apply
```

Sem `--apply`, apenas gera staging. Para aplicar uma saída já conferida:

```bash
python scripts/connect_index_opening_grammars.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --apply-staged data/index_catalog/opening_connections_nova_execucao/connections.sqlite
```

A extração e os mapas são regenerados do OCR, sem o banco antigo de extração.
O catálogo informado serve para reconciliar IDs e ocorrências existentes.
A transação de aplicação é aditiva e idempotente; conflitos de identidade
provocam rollback. `opening_candidate_support` retém evidências mesmo quando
outro candidato do mesmo arquivo já possui score superior. Hashes são
proveniência; alterações de bytes não invalidam uma citação ainda presente.

Saídas: `extraction/`, `connections.sqlite`, mapas JSONL, inventário de fontes,
`items.csv`, `summary.json` e `report.md`. A receita e seus hashes, hashes do
código, fontes e spans permitem inspecionar a execução. Não é preciso manter
cópias integrais do catálogo para aplicar esta camada.

```bash
python scripts/audit_index_section_provenance.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/section_provenance_audit.json
```

Esse auditor abre o catálogo somente leitura. A implementação foi verificada
com 114 testes focados, incluindo isolamento de referências por span,
conflitos de proprietário, limite do Nomocanon dentro da página, pontuação
de cânones, herança local, título literal, associação à seção, idempotência,
conservação de evidências e rollback.
