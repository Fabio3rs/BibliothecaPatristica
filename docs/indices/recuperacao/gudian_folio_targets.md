# Localização dos fólios Gudianos no PG091

Implementação determinística: `tools/indexing/gudian_folio_targets.py`.
Contrato: `build_map(root)`, `locate(entry, mapping)` e `diagnose(entry, mapping)`;
o executor comum é `scripts/locate_reviewed_index_sections.py`.
Testes: `tests/test_gudian_folio_targets.py`.

## Convenção e evidência

O aviso da página física 821 diz **Numeri respondent foliis libri Gudiani typis
grandioribus expressis.** A gramática de extração já conserva a convenção como
`gudian_folio_side`. Não se aplicam offsets nem mapas de colunas PG a essa notação.

No corpo dos *Ambigua*, aparecem marcadores como `(120 a)` e `(120 b)` em
caracteres maiores. Conferência do fac-símile `teste/PG091/images/PG091-590.png`
em 2026-11-07 confirma ambos na coluna grega. A conferência independente de
`teste/PG091/images/PG091-698.png` confirmou `(213 a)` no meio da coluna e
`(213 b)` no pé: o arquivo seguinte precisa permanecer candidato à continuação.

A leitura encontra a abertura literal `MAXIMI DE VARIIS DIFFICILIBUS LOCIS`
nos arquivos físicos 564 e 570. São reinícios da digitalização, não duas
conversões numéricas diferentes. Cada abertura inicia uma sequência independente;
intervalos não cruzam de uma sequência para outra. O encerramento é a abertura
`S. MAXIMI CONFESSORIS HYMNI.` na página mista 771. Marcadores após essa abertura,
no índice, no aparato ou em notas não alimentam o mapa.

Cada evidência guarda arquivo, hash, intervalo literal, marcador, trecho e
sequência. Hash registra proveniência, não bloqueia reexecução após editar OCR.

## Regras

1. Ler marcadores entre parênteses ou colchetes, com número e lado `a`/`b`.
   No contexto delimitado, `α`/`β` são variantes OCR explícitas dos lados; guardar
   `side_raw`, `side_normalized` e o texto original. Aceitar ponto e chamadas
   sobrescritas/asteriscos dentro do delimitador (`(104 b **)`, `(104 b ᵇᵇ)`).
   Não converter maiúsculas, números sem lado ou comentários arbitrários.
2. Checar apoio na sequência local, até quatro arquivos físicos e oito lados de
   fólio. Marcadores isolados contraditórios permanecem candidatos de score baixo
   com `numeral_outside_local_sequence`; não servem de âncora a intervalos.
3. Dar prioridade ao arquivo que contém o marcador literal. Preservar os arquivos
   posteriores até o próximo marcador sustentado, inclusive o arquivo onde esse
   marcador começa: o trecho anterior pode ser continuação do fólio procurado.
4. Sem marcador direto sustentado, procurar limites numéricos antes e depois,
   dentro dos mesmos tetos. Conservar todos os arquivos do menor intervalo por
   sequência, sem extrapolar fora de âncoras. Repetições de digitalização continuam
   como alternativas. Ao fim da obra, conservar uma cauda de até dois arquivos
   entre o último marcador sustentado e o encerramento literal.
5. Unir alternativas por arquivo, mantendo evidência de cada átomo da lista.
   `diagnose` distingue registros com algum candidato daqueles em que todos os
   átomos têm candidatos. Nenhuma dessas condições certifica correção semântica.

Os scores ordenam tipos de evidência (literal, continuação, intervalo e anomalia);
não são probabilidades. A ordem física dentro do OCR delimita sequência, não uma
localização certificada dentro da página. Não se usam bboxes LLM para recortar ou
certificar a posição.

## Resultado sobre o suplemento de 2026-11-07

Fonte: `data/index_catalog/grammar_expansion_20261107_002/supplement/search.sqlite`,
aberta somente leitura. Mapa reconstruído diretamente do OCR atual:
291 marcadores, 208 arquivos físicos de corpo, 564–771.

| Medida | Quantidade |
|---|---:|
| Registros PG091 | 1.509 |
| Com algum arquivo candidato | 1.486 |
| Sem arquivo candidato | 23 |
| Com candidatos para todos os átomos | 1.466 |
| Átomos número/lado | 2.377 |
| Átomos com candidato | 2.334 |
| Átomos sem candidato | 43 |
| Links a arquivos distintos por registro | 4.511 |

Essas contagens incluem ocorrências de digitalizações repetidas. Não representam
verbetes históricos distintos, recall contra fac-símile ou destinos certificados.
Antes de aceitar variantes de letra e chamadas tipográficas, apenas 2.299 átomos
tinham candidatos; a ampliação recuperou 35 sem alterar a fonte.

Entre os 43 átomos pendentes, 11 são `264 b` e oito `104 a`. Os demais incluem
numerais muito distantes da sequência, como `1 b`, `406 b` e `486 a`. Não se
corrige automaticamente um dígito do índice ou do corpo para fazê-los encaixar.
Alguns marcadores no corpo são claramente discordantes da vizinhança textual,
como `(103 a)` em 575 ou `(256 b)` em 751; permanecem sinalizados.

A relação `119 b` não tem marcador reconhecido no OCR atual, mas recebe o
intervalo 588–590, delimitado por `119 a` e `120 a`; o arquivo 589 está incluído.
Esse é um exemplo da distinção entre localizar arquivos úteis e certificar uma
passagem exata.

## Reexecução e testes

```bash
python -m pytest -q tests/test_gudian_folio_targets.py
```

Onze testes verificam marcadores, variantes, spans, fontes excluídas, limites,
continuações, listas, repetição de digitalização, anomalias e casos reais.
Para gerar overlays, usar o executor comum após adicionar a rota
`gudian_folio`/namespace `gudian_folio_side`. O módulo não modifica bancos, fontes
ou índices canônicos e não chama modelos.
