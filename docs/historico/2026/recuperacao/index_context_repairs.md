# Correções mecânicas de contexto e segmentação

Esta página registra o piloto. A [revisão global posterior](../catalogo/index_catalog_parser_review.md)
ampliou a busca e gerou `context_repairs_global_002`, que substitui o suplemento
do piloto na consulta. Não combine ambos: contêm correções dos mesmos IDs.

Execução de 2026-11-06: `data/index_catalog/context_repairs_002/`.
Produz um suplemento pesquisável, sem alterar OCR, catálogo principal ou
resolvedores canônicos. Não executa inferência. A saída `_001` é preliminar;
use `_002`, gerada depois da revisão dos parsers.

## Resultado e denominadores

Entrada: 401 registros de busca, correspondentes a 381 grupos em 28 arquivos,
selecionados pelos diagnósticos da campanha `editorial_patterns_pilot_004`.
Não é uma nova varredura dos 407 volumes.

| Operação | Registros | Efeito na busca |
| --- | ---: | --- |
| Romano recuperado do fim do proprietário | 320 | Contexto transferido para a apresentação da referência |
| Proprietário concatenado resegmentado | 51 | Referência associada à cláusula local, com contexto principal quando disponível |
| Romano ainda ambíguo | 30 | Original preservado; duas hipóteses e evidências anexadas |
| Cláusulas adicionais de PG110 | 192 | Novos registros com referência literal e spans próprios |
| Novos destinos físicos | 0 | Faltam mapas aplicáveis às seções tratadas |

As 371 substituições conservam o ID e **não aumentam** a quantidade de entradas:
PG122, 162; PL101, 158; PG110, 51. O suplemento contém 563 linhas: 371
substituições e 192 cláusulas adicionais. Estas incluem subverbetes e fragmentos;
não são 192 lemas completos certificados. Os 30 casos ambíguos ficam na tabela
`item_annotations`, além dos registros originais ainda pesquisáveis.

Nenhum dos registros selecionados tinha candidato físico nas três camadas de
destinos consultadas. O código preserva candidatos e evidências quando existem;
essa preservação também possui teste específico.

## Parsers e evidências

`tools/indexing/roman_owner_context.py` reconhece romano canônico ao fim de um
proprietário imediatamente anterior à referência numérica. Exige correspondência
local do texto e separadores compatíveis. Exemplo: `Jonathas heros, I` / `152`
passa a `Jonathas heros` / `I, 152`. O literal completo continua na proveniência.
Não interpreta `I` como volume Migne. Números anteriores no proprietário,
separadores ausentes e outras ambiguidades mantêm hipóteses alternativas.

`tools/indexing/line_entry_recovery.py` reconhece linhas com término numérico,
progressão de iniciais, listas e subcláusulas dentro de um mesmo bloco OCR.
Cada proprietário e referência recebe span absoluto; a cobertura distingue
proprietário, referência, separador e resíduo. Conserva relações entre lema e
sublema: `Δαρεῖος — Ὑστάσπου`, por exemplo. O escopo começa no proprietário
anterior disponível; fragmentos como títulos de função podem continuar sem o
nome que os antecedia. Isso é sinalizado e não impede sua pesquisa como candidato.

Nos 40 grupos concatenados de PG110, o parser propôs 232 cláusulas e contabilizou
5.619 caracteres sem sobreposição. Quarenta cláusulas contêm as referências dos
grupos já representados; as outras 192 foram acrescentadas. A integração também
verifica sobreposição contra os spans já existentes no catálogo.

Conferência visual pontual em
[PG110/655](../../../../teste/PG110/images/PG110-655.png):

- `Λέα` possui `79` no impresso, omitido pelo OCR atual.
- Na lista de `Μαρία`, o impresso tem vírgula após `593`; o OCR tem ponto,
  interrompendo a continuidade da lista.

Essas observações não foram convertidas em reparos automáticos de fonte.
O parser sinaliza fronteira suspeita e continuação numérica após ponto. As
ambiguidades acompanham também os registros filhos. Não houve revisão visual
independente de todos os 563 registros; as contagens medem estrutura recuperada,
não precisão ou recall certificados.

## Mapas de destino

O script faz inventário de compatibilidade dos perfis existentes; não implementa
um novo resolvedor. Nos 320 registros com romano, não há perfil de mapa disponível
nesse inventário. Nos 51 registros de PG110, o perfil existente cobre 661–665,
enquanto os grupos corrigidos estão em 648–659. O perfil página/linha do glossário
não foi estendido ao índice anterior. A origem dessa distinção está em
[pg110_page_line_candidates.md](../pg/pg110_page_line_candidates.md).

Portanto, o ganho desta rodada é de extração e associação pesquisável; a cobertura
de destinos físicos não mudou. A próxima integração deve mapear a edição/série
citada, mantendo candidatos aproximados quando sustentados por evidência.

## Execução e uso

```bash
python scripts/repair_index_context.py \
  --patterns data/index_catalog/editorial_patterns_pilot_004 \
  --survey data/index_entry_parser/global_targets_20261106_004 \
  --catalog data/index_catalog/search_candidates_002/search.sqlite \
  --relations-db data/index_catalog/editorial_relations_global_003/relations.sqlite \
  --relations-db data/index_catalog/pl217_epistle_destinations_007/relations.sqlite \
  --relations-db data/index_catalog/pl027_chronicle_destinations_005/relations.sqlite \
  --out data/index_catalog/context_repairs_003
```

A saída deve ser nova. São gerados `search.sqlite` (WAL), `items.jsonl`,
`repairs.jsonl`, `summary.json`, `manifest.json` e `report.md`. O manifesto registra
fontes, grupos, linhas do catálogo, implementação e caminhos das camadas usadas.

```bash
python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --supplement-db data/index_catalog/context_repairs_002/search.sqlite \
  --query 'Δάξυμον'
```

Pode-se repetir `--supplement-db` para incluir
`data/index_catalog/historical_source_reconciled_002/search.sqlite` e acrescentar
os `--relations-db` acima para os demais registros do catálogo. As correções
copiam os destinos disponíveis na geração; regenere o suplemento se novas
camadas de destinos forem produzidas posteriormente.

`item_replacements` substitui a ocorrência antiga na visão de busca: pesquisar
um nome removido do proprietário concatenado não retorna indevidamente suas
referências. A linha original permanece nos metadados. Suplementos conflitantes
para o mesmo ID ou feitos para uma linha posteriormente alterada são detectados.

Após correção de OCR, regenere a extração/fila quando os offsets mudarem, depois
este suplemento. Uma diferença no hash da página não bloqueia a proposta quando
os spans locais permanecem exatos. Mudanças no trecho local exigem reconciliação
dos spans; não se deslocam referências silenciosamente.

## Validação

44 testes focados passaram nas suítes de contexto romano, segmentação por linhas,
integração de correções, busca e reconciliação histórica. Incluem casos negativos
entre blocos, preservação de fontes, deduplicação, contexto dos subverbetes,
retenção de destinos e exclusão de correspondências FTS obsoletas.

```bash
python -m pytest -q tests/test_index_context_repairs.py \
  tests/test_index_candidate_search.py tests/test_historical_source_reconciliation.py \
  tests/test_roman_owner_context.py tests/test_line_entry_recovery.py
```

A execução real passou `PRAGMA quick_check`; buscas de `Jonathas` e `Δάξυμον`
confirmaram o consumo do suplemento. Não foram escritos os bancos de OCR,
Tesseract ou o banco principal.
