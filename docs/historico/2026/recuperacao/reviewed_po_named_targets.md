# Destinos mecânicos dos índices canônicos e documentais de PO008/PO018

Implementação: `tools/indexing/reviewed_po_named_targets.py`, API
`build_map(root: Path) -> dict` e `locate(entry, mapping) -> list`. O mapa é
serializável em JSON; lê somente os OCRs atuais das faixas documentadas abaixo.
Não depende do banco de extração para reconstruir os mapas, não altera fontes
nem consulta modelos. Os caminhos são descobertos por volume e número físico,
exigindo unicidade. Os números de destino **não** são uma tabela de offsets
fixos: são recalculados dos cabeçalhos e títulos literais atuais.

## PO008: página do fascículo, não cânon nem página do volume

A folha de rosto física563 abre `LES " 127 CANONS DES APOTRES "`. A tabela
alfabética física706 explica:

> Les chiffres romains indiquent le livre; les chiffres gras, le numéro du canon; les autres chiffres, la pagination du fascicule.

Fonte da explicação: `teste/PO008/text/b44b3c65-b6a1-4d11-84f8-04b95b885221-706.txt`.
O intervalo revisado do texto é físico563–705; as tabelas começam706. A seleção
das faixas é uma decisão editorial documentada, não uma inferência de destino.

O algoritmo lê somente blocos iniciais `cabecalho`, identificando INTRODUCTION
ou CANONS DES APOTRES. Prefere o número entre colchetes; quando há dois números
sem colchetes, toma o menor como candidato do fascículo. Exige concordância com
pelo menos dois cabeçalhos vizinhos, até quatro arquivos de distância. Ausência
ou corrupção é interpolada apenas entre duas âncoras concordantes, no mesmo
escopo. Um cabeçalho OCR conflitante permanece na evidência da proposta; o
texto fonte não é corrigido.

A introdução sem número físico565 tem título explícito INTRODUCTION, seguido
imediatamente de duas páginas concordantes4/5. Produz o candidato de página3,
com score menor e `unprinted_opening_page_inferred`. Não se extrapola a folha de
rosto nem a permissão de impressão.

Mapa atual: **140 páginas editoriais3–142**, com73 cabeçalhos aceitos,
66 reconstruções locais entre âncoras e uma abertura sem número impresso.
As referências temáticas usam exclusivamente `editorial_locators.page_tokens`;
`canon_raw` e `book_raw` nunca viram páginas. As bíblicas usam apenas a cauda
de referências já isolada, sem os números de capítulo/versículo do proprietário.

Exemplo: `Aaron. I. 48, 77; 51, 81; 52, 88; 71, 113.` fornece físicos
639,643,650,675. Conferência visual de `teste/PO008/images/PO008-650.png` confirmou
o cabeçalho `[88]`, número de volume638, e a passagem francesa `les fils d'Aaron`
no corpo. Isto valida pontualmente a interpretação; não certifica toda a seção.

## PO018: códigos de documentos, não paginação

Fonte do índice: `teste/PO018/text/cd2a5d23-7480-4116-a783-fb49cc50a195-519.txt`.
São escopos distintos, com aberturas literais verificadas:

| Divisão do índice | Escopo físico | Abertura exigida |
|---|---:|---|
| Amulette(s) |409–433|AMULETTES CHRÉTIENNES|
| Liturgie |434–460|FRAGMENTS LITURGIQUES ET PRIÈRES|
| Livres canoniques |461–477|FRAGMENTS DE LIVRES CANONIQUES|
| Textes divers |478–509|TEXTES DIVERS DE LA LITTÉRATURE CHRÉTIENNE|

Títulos de documento começam com letra ou número + termo editorial reconhecido,
por exemplo `K. Amulette`, `2 Évangile`, `11) Anecdotes`. A enumeração introdutória
que junta vários títulos num bloco não vira início de documentos. Seu maior
número limita os códigos aceitos; isso exclui `24. Papyrus mutilus` do comentário
crítico físico482. Os títulos separados posteriores à enumeração são aceitos,
inclusive os classificados erroneamente como `nota` ou `rodape` pelo OCR.

Cada título abre um intervalo até o título seguinte. A página da transição é
preservada para ambos, pois pode conter fim de um documento e começo do outro.
Para uma remissão com vários documentos, preserva-se a união de todos os
arquivos. O score ordena a abertura antes das continuações; não indica
probabilidade calibrada ou certificação da passagem bíblica.

Exemplos atuais:

- AmuletteK: físicos422–423.
- AmuletteO: físicos427–430.
- Liturgie9: físicos447–448.
- Livres canoniques2: físicos462–464.
- Textes divers11: físicos500–503.

Inspeção visual de `teste/PO018/images/PO018-427.png` confirmou o início de O no
final da página, apesar de classificado `rodape`. A imagem
`teste/PO018/images/PO018-462.png` confirmou `2 Évangile de saint Luc, XXII. 44 à63`
no final da página. Mantemos462 para o início e463–464 como candidatos de
continuação; a presença do título não substitui a localização exata da passagem.

## Resultado sobre a extração revista

Entrada: `data/index_catalog/reviewed_missing_indices_20261107_003/extraction/search.sqlite`,
aberta em SQLite `mode=ro` durante a medição.

| Seção | Registros | Com candidato | Links distintos por registro |
|---|---:|---:|---:|
|PO008 índice temático dos cânones|568|556|1.589|
|PO008 passagens bíblicas|162|162|179|
|PO018 passagens bíblicas por documento|31|31|82|
|Total|761|749|1.850|

As12 pendências são remissões textuais `Voir`, não falta de mapa numérico. Podem
ser encadeadas aos verbetes da mesma seção pelo executor de reconciliação.
O extrator preserva ambiguidades de negrito, segmentação e atribuição; os links
continuam candidatos navegáveis. Não há promoção canônica automática.

```bash
.venv/bin/python -m pytest -q tests/test_reviewed_po_named_targets.py
```

Onze testes: cabeçalho corrompido e vizinhos, reinício de paginação, abertura
sem número, enumeração versus título, página mista, nota versus cabeçalho,
número de cânon não interpretado como página, múltiplos documentos e evidências
literais, interiores de intervalos bíblicos, união das evidências de documentos
na mesma página e recusa de extrapolação da abertura sem cabeçalhos adjacentes.
O teste de corpus relê somente os dois escopos restritos.

Na revisão v2, a lista de páginas bíblicas reutiliza `scoped_body_numbering.page_list`:
`89-91 et94` preserva89,90,91,94 e seus spans originais. A deduplicação por arquivo
acumula evidências, tokens, incertezas e `localizations` de todos os documentos,
em vez de manter apenas o primeiro. O campo de incerteza é `uncertainties`.
Os totais do corpus acima permaneceram iguais;22 testes passaram contando as11
regressões da gramática de extração original.
