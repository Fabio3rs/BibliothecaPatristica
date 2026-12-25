# Consolidação relacional e busca experimental dos índices

Implementada em 2026-11-05. A extração já produz material estruturado; esta etapa
seleciona versões explícitas e transforma os registros aninhados em tabelas
consultáveis, com uma amostra da futura apresentação. Não altera o site, os OCRs,
as extrações de origem ou o banco principal. Não usa API, agentes ou embeddings.

## Resultado executado

Saída final: `data/index_entry_parser/structured_pg046_pl217_002/`.
Banco: `index.sqlite`, SQLite WAL. A rodada `_001` é anterior à inclusão do
controle de lacunas internas; usar `_002`.

| Entidade | Quantidade |
|---|---:|
| Fontes físicas selecionadas | 23 |
| Seções candidatas identificadas por chave original | 4 |
| Unidades textuais | 3.780 |
| Cláusulas candidatas | 4.479 |
| Grupos literais de referências | 4.479 |
| Resíduos | 39 |
| Relações de continuidade não montadas | 2 |
| Fragmentos dessas relações | 4 |

PG046 contribui com 769 unidades e 1.468 cláusulas; PL217, com 3.011 unidades
e 3.011 cláusulas. Não são 4.479 lemas nem 4.479 destinos confirmados.

Todos os hashes e spans das fontes selecionadas foram conferidos. O banco passou
em `integrity_check` e `foreign_key_check`. A suíte focada teve **113 testes
aprovados**, dos quais 19 cobrem a consolidação e busca novas, sem chamadas externas.

Há cinco consultas reais registradas em `search_checks.json`. A consulta
`"Oculi distorti"` recupera a cláusula `Oculi distorti quid`, PG046/635, com a
referência literal `594.`; o grupo completo permanece disponível como contexto.
`"Belli apparatus"` recupera `ibid.` literalmente, sem herdar um número por
inferência. Repetições de `Cum ex injuncto` permanecem ocorrências separadas.

`audit_checks.json` registra três cláusulas com números ainda dentro do texto,
em PG046/629 e 631. Podem indicar separação incompleta entre texto e referência:
`ejus erga Deum dilectio. 805; os pietatis`,
`ejus vita; 265 et seqq.; an apologiam instituerit` e
`fatum series immutabilis pro certa stellarum conjunctione; 151`.
São alertas mecânicos, não reparos aplicados. Não houve lacunas alfanuméricas
entre os spans atribuídos nesta amostra, o que não prova segmentação correta.

## Seleção de versões e preservação

Manifesto utilizado:
`data/index_entry_parser/profiles/structured_pg046_pl217_23.json`.
Contrato `structured-index-selection-v1`: uma escolha por arquivo físico, com
`source`, `sha256`, `physical` e exatamente uma origem:

- `db` e `run_id`: página de execução concluída do parser experimental;
- `artifact`: snapshot JSON completo de página.

`units` é uma contagem esperada opcional. `continuation_artifacts` admite listas
JSON de relações revisadas, com proveniência. Caminhos relativos são resolvidos
por `--root` (o repositório por padrão). O campo `source` de uma seleção de banco
precisa corresponder ao caminho cadastrado naquela execução.

A seleção atual usa a baseline de 23 páginas, substitui explicitamente PL217
pelas 13 páginas revisadas, PG046/635 pela segmentação revisada e PG046/637 pelo
snapshot posterior à correção humana de `optima`. Não escolhe por data e não
mistura versões da mesma página. Seleções duplicadas são rejeitadas.

Cada execução exige um diretório de saída inexistente. O banco fica sempre
dentro dele; não há opção de atualizar o banco de origem. Entradas SQLite são
abertas com `mode=ro` e `query_only=ON`. A gravação de dados ocorre numa transação;
erro de proveniência desfaz a carga. Uma saída com `FAILED.txt` não deve ser usada.

## Tabelas e consulta

| Tabela ou view | Conteúdo |
|---|---|
| `sources` | Caminho, volume, arquivo físico, hash e versão escolhida; JSON completo da página |
| `sections` | Chave regional original; título nulo enquanto não fornecido por evidência |
| `units` | Texto integral, versão original, contexto candidato, flags e estados de qualidade |
| `unit_fragments` | Spans de origem de cada unidade; atualmente um por unidade |
| `clauses` | Texto proprietário de cada grupo de referências, com seus próprios spans |
| `reference_groups` | Citação literal, vínculo com cláusula, namespace e herança preservados |
| `residuals` | Material que o parser não representou em unidades |
| `unit_unassigned_text` | Trechos alfanuméricos dentro de unidades, fora dos spans explícitos de cláusulas/referências |
| `continuations` / `continuation_fragments` | Relações e evidências de continuidade; não montam uma entrada |
| `index_rows` | Uma linha consultável por unidade, com origem e contagens internas |
| `clause_reference_rows` | Relação entre texto da cláusula e referência literal |
| `unit_search` / `clause_search` | Índices SQLite FTS5 para grupo integral e cláusula |

IDs derivam de caminho, hash e spans; não dependem do ID do parser. Mantêm-se
para a mesma fonte e os mesmos limites. Alterações de fonte ou de segmentação
produzem novas identidades. Ocorrências repetidas em spans diferentes não são
deduplicadas por semelhança textual.

O contrato inicial exige `reference_groups` explícitos com proprietário e span.
Formatos antigos que só tenham `references_raw` precisam de adaptador de origem;
o consolidador os rejeita em vez de inventar associação. A execução atual cobre
PG046/PL217, não consolida automaticamente as 214.498 unidades de outros perfis.

## Comandos

Consolidar novamente, sem inferência:

```bash
python scripts/consolidate_index_experiment.py \
  --manifest data/index_entry_parser/profiles/structured_pg046_pl217_23.json \
  --sample-size 16 --seed 42 \
  --out data/index_entry_parser/structured_pg046_pl217_proxima
```

Consultar a execução pronta:

```bash
python scripts/search_index_experiment.py \
  --db data/index_entry_parser/structured_pg046_pl217_002/index.sqlite \
  --volume PG046 --query '"Oculi distorti"' --limit 10
```

O padrão é buscar cláusulas e retornar somente seus grupos de referências, junto
com o contexto integral. `--scope units` busca todo o texto, inclusive conteúdo
ainda sem estrutura interna completa. `--query` aceita a sintaxe `MATCH` do FTS5.
O score BM25 ordena resultados; não é confiança editorial ou semântica. O
tokenizador é `unicode61 remove_diacritics 2`, sem lematização ou expansão livre
de grafias. O texto exibido reutiliza a normalização mecânica de espaços e
hifenização existente; `entry_raw` e os literais permanecem inalterados.

Consulta SQL equivalente sobre a camada relacional:

```sql
SELECT volume, physical, owner_raw, reference_literal, source_path
FROM clause_reference_rows
WHERE owner_raw LIKE '%Oculi distorti%';
```

## Export e apresentação

- `selection.json`: seleção usada; configuração, hashes e contagens também no banco.
- `summary.json` / `report.md`: estatísticas e significado dos resultados.
- `search_documents.jsonl`: todas as unidades, texto integral de busca e exibição,
  cláusulas, referências, origem, qualidade e pendências.
- `sample.json` / `sample.md`: amostra reprodutível por volume, multiplicidade de
  cláusulas e alerta de continuidade, mostrando o conteúdo completo.
- `search_checks.json` / `audit_checks.json`: verificações adicionais desta rodada,
  produzidas depois da execução; não são saídas automáticas da CLI.

Os caminhos de origem são caminhos de arquivos reais, não URLs de destino
inventadas. O export não contém links de destino; `destination_export_status`
indica que essa camada ainda não foi importada. Não são montadas continuações,
não se resolvem `ibid.`, tomos ou edições e não se inventam títulos ou pais.

`context_status=not_assessed` não significa ausência de contexto impresso.
`publication_status=review_required` é o estado de staging; não é uma conclusão
de que todos os registros estejam errados. A quantidade apta à publicação
permanece não medida. As flags do parser são preservadas, inclusive alertas que
podem ser excessivamente conservadores, como início em minúscula grega.

Próximo passo: usar essa camada consultável para revisar contexto e limites das
cláusulas, corrigir os poucos casos apontados e criar adaptadores para os demais
perfis. O site pode aproveitar texto revisado e a origem do índice antes de
todos os destinos serem resolvidos, mas este export ainda não publica conteúdo.
