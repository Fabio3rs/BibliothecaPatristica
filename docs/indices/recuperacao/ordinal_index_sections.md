# Regras dos Moralia e seções da vida de Porfírio

Campanha mecânica de 2026-11-06. Catálogo experimental atualizado; nenhum OCR,
banco canônico ou resolvedor de produção foi modificado. Nenhuma inferência paga.

## Resultado

| Volume | Índice físico | Registros | Referência literal no OCR | Com candidato físico |
| --- | --- | ---: | ---: | ---: |
| PG031 | 348–352 | 160 | 112 | 160 |
| PG065 | 640–641 | 103 | 103 | 103 |
| Total | 7 arquivos | 263 | 215 | 263 |

PG031 contém 80 enunciados latinos e 80 gregos. São ocorrências bilíngues,
não 160 assuntos distintos. PG065 contém as seções I–CIII em latim.
O material é um índice de regras/resumos de seções; não foi rotulado como índice
onomástico. Há **292 ligações registro–arquivo**:

- **248 registros** têm candidatos por abertura de divisão numerada no corpo.
  Dentro desse grupo, **48** dependem da reconstrução mecânica do número ausente
  no índice; não são correspondências inteiramente explícitas.
- **15 registros** têm somente uma janela candidata de **uma a três páginas**,
  delimitada pelas seções observadas antes e depois.
- Um ordinal grego conflitante conserva a leitura literal 76 e a alternativa 77.
  Uma continuação grega entre páginas continua incompleta e sinalizada.

Ter candidato para todos os registros desta seleção não significa que todos os
destinos sejam corretos ou que a transcrição integral esteja certificada.

Antes/depois do catálogo ativo:

| Métrica | Antes | Depois |
| --- | ---: | ---: |
| Registros | 377.625 | 377.888 |
| Com candidatos físicos | 293.727 | 293.990 |
| Sem candidatos físicos | 83.898 | 83.898 |
| Ligações registro–arquivo | 792.411 | 792.703 |
| Volumes representados | 259 | 261 |

## Convenções, limites e proveniência

O plano está em `docs/fixtures/internal_ordinal_sections.json`.

**PG031:** o índice enumera regras por números arábicos e ordinais gregos.
O corpo usa `REGULA` / `ΟΡΟΣ`; seus `Caput` / `Κεφάλαιον` são subdivisões e
não devem ser confundidos com as regras. O índice termina acima de
`ΑΡΧΗ ΤΩΝ ΗΘΙΚΩΝ.` no arquivo 352. A busca dos destinos percorre 352–434,
incluindo a abertura da regra LXXX. Não é uma busca por número de página.

No arquivo 349, o OCR conserva 24 linhas de enunciados em cada língua, mas omite
os números. O fac-símile mostra 6–29. A regra mecânica usa as referências 5 e 30
dos arquivos vizinhos e exige exatamente 24 linhas intermediárias, dentro da
mesma seção e língua. Guarda os números propostos em `internal_binding`, com
`inferred=true` e evidências dos dois limites. **Não preenche `reference_raw` com
números inventados**; a ausência literal continua registrada.

O arquivo 352 lê o ordinal grego de *Περὶ παρθένων* como 76, duplicando o anterior;
os vizinhos sugerem 77. A rotina preserva 76 e acrescenta 77 como alternativa,
sem corrigir o OCR ou excluir o destino da leitura literal.

**PG065:** o índice enumera as seções narrativas da vida de Porfírio; os números
de `CAPUT` pertencem a outra divisão. O corpo foi delimitado em 616–637,
terminando antes de `IN PRÆCEDENTEM VITAM`, abertura do comentário editorial.
Números romanos no início de parágrafos e marcadores isolados com ponto em
blocos de nota são candidatos de seção. Letras marginais sem ponto não servem.

As seções sem marcador reconhecido são 3, 5, 39, 59, 68–73, 80, 83 e 90–92.
Para essas 15, a rotina conserva todas as páginas entre os marcadores vizinhos
mais próximos quando cada limite tem um único arquivo, a ordem física é coerente,
todos os arquivos intermediários existem e a janela tem no máximo três páginas.
Usa `tier=bounded_internal_sequence`, score-base 20 (abertura explícita: 40) e
`target_page_in_bounded_section_window`. Não cria uma falsa ocorrência do número
na página. `--max-neighbor-pages 0` desliga essa ampliação.

A entrada III do índice termina com `fideli-` na coluna esquerda e continua com
`ter scripsit.` na direita do arquivo 640. A junção ocorre somente com hifenização,
continuação em minúscula e ausência de texto intermediário. `owner_fragments`
conserva ambos os spans literais; `search_label` apresenta a frase reunida.
A validação compara todos os fragmentos com o OCR original.

## Conferência visual

| Fac-símile local | Evidência |
| --- | --- |
| `teste/PG031/images/PG031-349.png` | Ordinais 6–29 impressos, ausentes no OCR atual |
| `teste/PG031/images/PG031-352.png` | Últimos enunciados do índice e abertura da regra I |
| `teste/PG031/images/PG031-370.png` | Regra XX sobre batismo, destino do enunciado com ordinal reconstruído |
| `teste/PG065/images/PG065-640.png` | Abertura do índice e continuação da entrada III entre colunas |
| `teste/PG065/images/PG065-616.png` | Abertura da vida e seções I–III; III está dentro da janela proposta 616–617 |
| `teste/PG065/images/PG065-631.png` | Marcadores LXVIII e LXX; 631 pertence à janela proposta 630–632 |

Cinco registros de exemplo e seus candidatos constam de `visual_checks.json`.
Conferência feita pelo agente durante desenvolvimento; não é amostra cega,
revisão humana nem estimativa de Recall@K/Precision@K.

## Scripts e reprodução

`tools/indexing/ordinal_index_formats.py` implementa as famílias `rule_number` e
`section_number`, fragmentos e propostas de sequência. As famílias são selecionadas
pelo plano, não pelo nome do volume. A localização reutiliza
`tools/indexing/internal_index_targets.py`. O runner existente passou a aceitar
limite final dentro do arquivo do corpo e `--max-neighbor-pages`.

```bash
python scripts/recover_internal_index_sections.py \
  --plan docs/fixtures/internal_ordinal_sections.json \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/ordinal_sections_replay_001 \
  --workers 2 --max-neighbor-pages 3
```

Exige saída nova e lê o catálogo somente para selecionar fontes; o plano explícito
funciona também para volumes já representados. Depois de correções do OCR, limites
por expressão literal são recalculados. Se a expressão mudar, ajuste o plano.
Preserva manifesto de fontes/hashes, spans, código, execução por página, resíduos,
propostas de ordinais, âncoras de destinos e SQLite separado. Hash não impede ler
uma versão corrigida.

Selecionado e incorporado: `data/index_catalog/ordinal_sections_20261106_003/`.
As rodadas 001/002 são diagnósticas. A rodada 004 reexecutou a população após a
incorporação e após reforçar a proteção contra junção através de texto interveniente:
`replay_comparison.json` comprova igualdade dos 263 registros e 292 vínculos.
O replay não foi importado novamente.

```bash
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/ordinal_sections_20261106_003/extraction/search.sqlite
python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
python scripts/consolidate_index_search.py verify \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

Não reincorporar automaticamente um replay de outra origem. Mudanças literais ou
de interpretação precisam da reconciliação já prevista pelo catálogo.

**Validação:** 80 testes focados passaram. A verificação global encontrou zero
registros/vínculos anteriores perdidos, zero arquivos candidatos ausentes,
`quick_check=ok` e 377.888 linhas FTS.

## Pendências e próximos volumes

As aproximações de sequência, marcadores isolados e janelas continuam disponíveis
na busca, identificadas como candidatos. Permanece a continuação grega da regra 60
entre arquivos 350–351; isso não impede oferecer o destino, mas afeta o enunciado
completo. O protocolo não mede omissões do OCR em todo o índice.

Restam 146 volumes sem registros: cinco com sinais de índice (PG130, PG150,
PG160, PL129 e PL148), 128 com outros sinais editoriais e 13 sem sinais.
A próxima etapa de cobertura é PG130/PG150; as cinco ausências não são prova de
que os índices não existam, apenas de que ainda não estão representados.
