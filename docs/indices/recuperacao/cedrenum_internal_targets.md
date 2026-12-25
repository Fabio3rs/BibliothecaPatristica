# Localização dos números internos de Cedreno

Implementação: `tools/indexing/cedrenum_internal_targets.py`.
Testes: `tests/test_cedrenum_internal_targets.py`.
Entrada: seção `PG122:index-in-georgium-cedrenum` extraída pela gramática
`analytic_inherited`; saída: arquivos OCR candidatos, nunca alteração da fonte.

## Evidência editorial

A abertura de PG122, arquivo físico 767, declara literalmente:
`Revocatur Lector ad numeros grandiores textui insertos.` Os números grandes
estão no texto latino; não são as colunas PG do cabeçalho nem a paginação
paralela `[P. 609]` impressa no grego.

Escopos revisados e relidos a cada execução:

| Partição candidata do índice | Corpo | Evidência dos limites |
| --- | --- | --- |
| I | PG121, físicos 18–589 | `Multi ante nos religiosi`, marcador final 1077 |
| II | PG122, físicos 12–189 | `CEDRENI HISTORIARUM`, até `MONITUM EDITORUM.` na página mista 189 |

A ligação I/II com esses corpos é uma interpretação editorial candidata,
apoiada pelas sequências e pelas comparações abaixo. Não se afirma que os
romanos sejam universalmente equivalentes aos volumes PG. Todas as saídas
mantêm essa incerteza.

Fac-símiles examinados nesta implementação, sem recorte por bbox de LLM:

- `teste/PG121/images/PG121-030.png`: o grande **22**, Nemrod e Assur na
  mesma passagem. É compatível com o verbete `Assur Nemrodi f`, `I, 22`.
- `teste/PG121/images/PG121-550.png`: grandes **1001, 1002, 1003**, distintos
  do cabeçalho 1087–1088 e de `[P. 568]`.
- `teste/PG122/images/PG122-012.png`: abertura `1-278`, depois **279, 280**,
  enquanto o grego começa em `[P. 609]`.
- `teste/PG122/images/PG122-089.png`: grandes **435, 436**; a passagem relata
  a morte de Aaron por seu irmão Samuel, compatível com `A Samuele fratre
  interficitur, II, 435` na abertura do índice.

Essas verificações são exemplos de desenvolvimento, não uma amostra cega de
precisão. Referências II inferiores a 278 não recebem um deslocamento inventado.
O marcador inicial `1-278` não autoriza preencher todos os números intermediários.

## Algoritmo determinístico

1. Lê os limites e a nota editorial diretamente dos arquivos atuais. Guarda
   texto, offsets e hash para proveniência; o hash não bloqueia OCR atualizado.
2. Coleta números arábicos apenas em blocos `texto_principal`, excluindo
   chamadas entre parênteses e paginação entre colchetes. Uma janela local de
   letras evita usar a numeração da coluna grega como marcador latino.
3. Reconstrói a cadeia crescente dominante. Cada salto admite no máximo 14
   unidades numéricas e 8 arquivos físicos; cadeias menores que 15 ocorrências
   são insuficientes. Essa seleção evita que contagens, datas e meses repetidos
   criem falsos números em páginas distantes. Nenhuma razão fixa entre número e
   posição física é usada.
4. Conserva ocorrências alternativas do mesmo número a até uma página do
   marcador selecionado. Cada uma mantém sua evidência literal.
5. Para marcador encontrado, inclui sua página e, quando aplicável, as páginas
   de continuação até o sucessor imediato, limitado a dois arquivos adiante.
6. Para marcador ausente, conserva todos os arquivos do intervalo sustentado
   por dois marcadores próximos: diferença numérica máxima 8 e extensão física
   máxima 4. Não extrapola antes/depois da sequência nem entre namespaces.
7. Lê listas com múltiplos romanos e segue somente as cadeias de `ibid.` e
   romano implícito preservadas pelo extrator. `ibid., II, 435` conserva ambas
   as partes; `ibid. 7` conserva a referência anterior e registra o 7 como átomo
   não interpretado. Não declara essa lista completa.

Scores ordenam evidência (literal sequenciado, continuação, intervalo). Não são
probabilidades. Os candidatos não certificam associação semântica ou o trecho.
Mudanças fortes no layout ou grandes lacunas podem interromper a cadeia; o caso
permanece pendente em vez de receber um destino numérico distante.

## Medição da execução inicial

Fonte: `data/index_catalog/grammar_expansion_20261107_002/supplement/search.sqlite`,
somente registros PG122; leitura do banco em `mode=ro`.

| Medida | Quantidade |
| --- | ---: |
| Registros | 631 |
| Com pelo menos um arquivo candidato | 629 |
| Links para arquivos físicos | 1.084 |
| Átomos de referência, incluindo não interpretados | 694 |
| Átomos com candidatos | 686 |
| Registros sem átomo pendente | 625 |
| Números distintos ancorados na cadeia I | 1.015 |
| Números distintos ancorados na cadeia II | 290 |

Pendências preservadas: `II, 47`, `II, 776`; números adicionais de `ibid.`
19, 23, 7; arábicos 809, 1066, 1040 sem namespace comprovado no contexto
herdado. Ter 629 registros com candidato não significa localizar integralmente
629 listas ou certificar 629 interpretações.

Os escopos compreendem 750 arquivos; 1.023 ocorrências de marcadores na cadeia I
e 294 na II. Números ausentes entre âncoras podem ser candidatos delimitados,
sem serem declarados impressos no OCR.

## Reconstrução

O executor `scripts/locate_reviewed_index_sections.py` usa `build_map(root)`,
`locate(entry, mapping)` e `diagnose(entry, mapping)` deste módulo. Mapas são
JSON serializáveis e guardados junto ao overlay pelo executor compartilhado.
A integração ao catálogo experimental é separada. Este módulo não escreve em
bancos, não chama modelos e não modifica OCR.

```bash
.venv/bin/python -m pytest -q tests/test_cedrenum_internal_targets.py
```
