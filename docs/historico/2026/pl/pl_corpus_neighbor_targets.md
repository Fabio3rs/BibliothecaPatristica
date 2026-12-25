# PL218: recuperação de destinos por cabeçalhos vizinhos

Rodada de 2026-11-07. Escopo: 2.417 registros extraídos do índice III de autores
de PL218. Finalidade: recuperar arquivos OCR candidatos, sem certificar a
identidade do autor ou a passagem e sem alterar OCR ou bancos canônicos.

## Regra mecânica

`tools/indexing/pl_corpus_author_targets.py`, versão 3, reutiliza em readonly
`data/editorial_page_estimator.db`. Para cada tomo/coluna explícito, enumera
cabeçalhos até 12 colunas antes/depois e relê as fontes atuais. A enumeração
do cache não é evidência suficiente: os números das âncoras precisam existir
literalmente no cabeçalho atual, com spans preservados.

1. Um par ímpar/par consecutivo literal mantém prioridade (.90).
2. Na falta dele, duas páginas físicas distintas, separadas por até seis
   arquivos, precisam concordar com a progressão de duas colunas por arquivo.
   Pelo menos uma deve conter um par consecutivo. A interpolação recebe .82.
3. Além das âncoras, permite-se extrapolar no máximo dois arquivos, exigindo
   pares consecutivos nas duas âncoras; score .64.
4. O destino inferido precisa conter corpo textual. Pares explícitos
   contraditórios no destino ou dentro da ponte interrompem a propagação.
5. Preservam-se alternativas de arquivos e as duas testemunhas locais mais
   próximas. Não se presume um deslocamento único para o volume inteiro.

Scores expressam prioridade de evidências, não probabilidades calibradas.
Um cabeçalho novo que não consta do cache ainda pode exigir a atualização
explícita daquele cache. A receita de regeneração está em
[pl_corpus_index_grammar.md](pl_corpus_index_grammar.md).

## Resultado medido e incorporado

| Medida | Antes | Depois da seleção revisada |
| --- | ---: | ---: |
| Registros da seção | 2.417 | 2.417 |
| Com algum arquivo candidato | 1.624 | 2.067 |
| Sem arquivo candidato | 793 | 350 |
| Vínculos registro–arquivo | 2.578 | 3.322 |

Ganho: **443 registros antes sem destino e 744 vínculos novos**, afetando 691
registros ao incluir alternativas adicionais para registros já localizados.
Os 2.578 vínculos anteriores conservam integralmente scores e evidências.

A saída bruta do localizador contém 2.068 registros localizados, 349 sem
candidato e 3.323 vínculos. Uma exclusão visual documentada abaixo explica a
diferença para o que foi incorporado. Não somar saída bruta e delta.

O catálogo global passou de 362.750 para **363.193 registros com candidatos**,
em 393.468 registros (92,306%); restam **30.275 sem candidato**. São 928.034
vínculos, em 273 volumes representados. Contagens não equivalem a verbetes
impressos únicos nem medem acerto dos destinos.

## Conferência visual e exceção preservada

Quatro registros recém-localizados foram sorteados com seed 20261107;
outros dois foram selecionados para examinar extrapolação curta. Conferência
feita pelo assistente, sem constituir gold humano ou estimativa de precisão:

| Entrada | Fac-símile de destino | Resultado |
| --- | --- | --- |
| Cerealis Castellensis | `teste/PL058/images/PL058-382.png` | Colunas 755/756 e nome compatíveis |
| Clodoveus II | `teste/PL087/images/PL087-337.png` | Colunas 661/662 e nome compatíveis |
| Willelmus Calculus | `teste/PL149/images/PL149-393.png` | Colunas 777/778 e nome compatíveis |
| Warnaharius | `teste/PL070/images/PL070-072.png` | Número localizado, mas autor incompatível |
| Clementianus Fortunatus | `teste/PL007/images/PL007-146.png` | Colunas 285/286 e título compatíveis |
| Stephanus Langton | `teste/PL190/images/PL190-220.png` | Colunas 407/408 e título compatíveis |

Na fonte `teste/PL218/images/PL218-120.png`, coluna esquerda, letra W,
Warnaharius tem **LXXX, 135**. O OCR atual lê **LXX, 135**. Isso envia a busca
ao volume PL070, cujo destino contém Cassiodorus. O vínculo foi excluído do
delta, sem editar OCR nem inventar uma confirmação do destino em PL080.
Essa exclusão é preservada em
`docs/fixtures/index_rebuild/pl_corpus_neighbor_reviews.json`, com fonte,
referência OCR, leitura visual e arquivo rejeitado. O seletor verifica a
identidade da ocorrência antes de aplicar a exclusão. Após corrigir o OCR,
reextrair a fonte e revisar a aplicabilidade desse registro.

## Reprodução

Primeiro reconstruir a extração com o plano
`docs/fixtures/index_rebuild/pl_corpus_index_sections.json`, conforme
[priority_index_recovery.md](../recuperacao/priority_index_recovery.md). O catálogo usado
para selecionar novos vínculos precisa conter essas mesmas ocorrências.

```bash
.venv/bin/python scripts/locate_reviewed_index_sections.py \
  --extraction data/index_catalog/pl218_authors_20261107_001/supplement/search.sqlite \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --workers 20 --out data/index_catalog/pl218_neighbor_targets_NEW

.venv/bin/python scripts/select_new_index_links.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/pl218_neighbor_targets_NEW/relations.sqlite \
  --reviews docs/fixtures/index_rebuild/pl_corpus_neighbor_reviews.json \
  --out data/index_catalog/pl218_neighbor_targets_NEW/new_links.sqlite

.venv/bin/python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/pl218_neighbor_targets_NEW/new_links.sqlite
```

`select_new_index_links.py` abre as entradas readonly, escreve somente o
delta SQLite com WAL e recusa sobrescrever saída existente. O delta depende
do estado do catálogo: após esta integração, repetir a seleção produz zero
novos vínculos. A extração e localização completas continuam reproduzíveis.

## Validação e próximos casos

82 testes focados passaram. Incluem paginação reiniciada, âncoras discordantes,
arquivo sem corpo, cabeçalho alterado, proibição de extrapolação longa,
alternativas físicas, fragmentos `9:9` e preservação dos vínculos anteriores.
As execuções com 20 e 1 worker produziram o mesmo hash lógico:
`50121e7ce4de65f7ad7a42e68383b212138fd6ee45993741a3364a3fe676302d`.
15.680 verificações de spans em 3.844 fontes não encontraram divergências.
Integração repetida não altera contagens.

Saídas: `data/index_catalog/pl218_neighbor_targets_20261107_001/`, incluindo
`validation.json`, `comparison.json`, `visual_sample.json`, `edge_sample.json`,
`new_links.summary.json` e `integration.json`.

A saída bruta ainda tem 549 localizadores sem candidato: 392 numéricos sem
suporte no cache/sequência, 78 remissões textuais, 27 intervalos de tomos sem
coluna, 31 fragmentos/prefácios romanos, 19 tomos fora do corpus declarado e
2 intervalos de tomos inválidos. A exclusão visual acrescenta uma pendência.
Esses são localizadores, inclusive em registros parcialmente localizados,
não 550 registros distintos. Próximo alvo delimitado: resolver `vide` por
junção com os nomes deste mesmo índice, conservando homônimos e alternativas.
