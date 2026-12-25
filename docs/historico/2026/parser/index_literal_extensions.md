# Extensões mecânicas de referências literais

Rodada de 2026-11-05, somente em staging. Reutiliza `recover_subdivision_clauses.py`, a leitura XML e o consolidado `data/index_entry_parser/recovered_consolidation_003/structured/index.sqlite`. As gramáticas adicionais estão em `tools/indexing/index_literal_extensions.py`.

## Resultados selecionados

Foram consideradas 480 páginas: 457 examinadas, 23 versões locais de PG046/PL217 preservadas. Não houve fonte alterada nesta rodada. Não se trata de uma nova varredura dos 407 volumes.

| Família | Propostas | Páginas com propostas | Diretório em `data/index_entry_parser/` |
|---|---:|---:|---|
| Duas colunas literais | 200 | 2 (PL088/672–673) | `paired_columns_001` |
| Remissões textuais | 131 | 74 | `textual_crossrefs_002` |
| Localizadores dependentes de contexto | 96 | 35 | `dependent_locators_002` |

São **427 propostas adicionais**, sem sobreposição entre si, com as 3.356 cláusulas da rodada anterior ou com referências já atribuídas no consolidado. Não representam 427 novos lemas certificados nem 427 destinos resolvidos. As 200 linhas de PL088 preservam 400 células, incluindo travessões — não 400 referências materiais comprovadas.

As propostas abrangem, respectivamente, 11.053, 4.618 e 3.809 caracteres, incluindo espaços. Os denominadores dos trechos examinados pelas famílias se sobrepõem e não devem ser somados como cobertura independente. Os resíduos continuam explícitos em `accounting.jsonl`.

Cada saída contém `clauses.sqlite` em WAL, propostas, exclusões, inventário de fontes, particionamento de caracteres, manifest, estatísticas e amostra reproduzível ainda não certificada. O tipo de referência e seus detalhes ficam em `evidence_json` e no JSONL. Remissões não são contadas como referências materiais. Todas as saídas continuam com `import_ready: false`.

## Regras e limites

- `paired-columns`: exige cabeçalho literal `F. C.` e assinatura repetida de duas células no bloco/região. Preserva posição, valor e span de cada célula. Aceita intervalos e travessões, inclusive uma idade expressa no texto do proprietário. Recusa terceira célula, posição perdida, remissão misturada e proprietário não estabelecido. Quebras locais de linha são preservadas, com união candidata somente quando há evidência textual de continuação; não há ligação entre arquivos.
- `cross-references`: registra proprietário e alvo textual literal de `Vide`, `v.` e `Cf.` em linhas completas. Não resolve o alvo em outro verbete. Recusa misturas com números arábicos/romanos ou outras remissões, além de alvos truncados. Uma remissão inicial sem proprietário seguro continua residual.
- `abbreviations`: registra `ibid.`, `ib.` e `ibidem` como dependências não resolvidas, com alvo nulo. Localizadores explícitos funcionam como separadores. Não copia números anteriores. Contextos numéricos não atribuídos, fronteiras de parágrafos e referências de outro namespace permanecem pendentes.

As [explicações editoriais próximas](../../../indices/extracao/index_editorial_conventions.md) estão documentadas com fontes e conferência visual. Elas não são aplicadas globalmente aos volumes. Em PL088, o início interno de `INDEX ALTER` interrompe a gramática temática; o cabeçalho corrente `CONSONANTIA CAPITULORUM`, sozinho, não encerra o trecho anterior. Os dois tipos de tabela permanecem distintos.

## Validação e regressões

A inspeção textual dos maiores candidatos encontrou remissões cujo suposto proprietário ainda continha referências romanas (`lxix.`, `CCXXXIX`, etc.). Foi acrescentada uma abstenção específica e teste negativo. A primeira saída de remissões tinha 150 propostas; a selecionada tem 131. Não somar os ensaios `_001` às versões selecionadas `_002`.

`literal_extensions_audit_001/audit.json` registra conferência de spans, ausência de sobreposição com ocorrências anteriores, `quick_check` e chaves estrangeiras. `crossref_development_diff.json` lista as propostas retiradas e acrescentadas durante o desenvolvimento. A família padrão `lowercase-ab` foi reexecutada e deve conservar as 3.356 propostas anteriores; incluir novas regiões temáticas é uma opção das extensões, não uma ampliação silenciosa do perfil padrão.

Os testes cobrem posições perdidas, três células, travessões, idade no proprietário, continuação de linha, limites internos, algarismos romanos em remissões, `ibid.` sem herança, conservação dos caracteres, spans, hashes e proteção de propostas anteriores. A inspeção textual usada para desenvolver regras não constitui estimativa cega de precisão. A conferência visual desta rodada cobriu as notas e cabeçalhos editoriais, não a totalidade das 427 propostas.

Resultado local: **103 testes passaram**, reunindo `test_subdivision_clause_recovery`, `test_index_literal_extensions`, `test_structured_index_experiment`, `test_recovered_index_consolidation`, `test_index_extraction_recovery` e `test_residual_recovery_campaign`. A reexecução da família padrão confirmou 3.356 propostas em 31 páginas, com a distribuição anterior preservada.

## Reprodução

Usar novos diretórios de saída. Exemplo para a primeira família:

```bash
python scripts/recover_subdivision_clauses.py \
  --db data/index_entry_parser/recovered_consolidation_003/structured/index.sqlite \
  --family paired-columns \
  --exclude-proposals data/index_entry_parser/subdivision_clauses_004/proposals.jsonl \
  --out data/index_entry_parser/paired_columns_proxima
```

Para remissões, usar `--family cross-references` e acrescentar `--exclude-proposals` apontando às propostas selecionadas de duas colunas. Para abreviações, usar `--family abbreviations` e proteger também as remissões selecionadas. A opção é repetível; valida hashes e spans das propostas protegidas e recusa sobreposição, sem cortar artificialmente o contexto de entrada. O manifest registra hashes desses insumos. Fontes alteradas desde o consolidado ficam adiadas para realinhamento.

Nenhuma chamada de inferência, alteração de OCR ou escrita nos bancos originais foi realizada. A seleção para consolidação, a reconstrução de hierarquia e os mapas de destinos continuam sendo etapas posteriores.
