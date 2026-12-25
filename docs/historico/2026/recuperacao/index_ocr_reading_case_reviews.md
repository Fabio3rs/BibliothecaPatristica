# Leituras divergentes nos índices: casos para busca de arquivos

O mapa editorial pode localizar corretamente o número que o OCR leu incorretamente.
Por isso, a investigação inclui tanto entradas sem candidato quanto controles já
ligados a arquivos. As alternativas permanecem separadas; o OCR e o banco canônico
não são modificados.

## Três casos conferidos no fac-símile

Imagem completa: `teste/PL167/images/PL167-921.png`, sem recorte. A conferência foi
feita pelo assistente, não por um revisor humano independente. IDs, spans, hashes,
modelos e alternativas estão em
[`fixtures/index_ocr_reading_case_reviews.json`](../../../fixtures/index_ocr_reading_case_reviews.json).

| Verbete | Referência no OCR atual | Leitura do impresso |
|---|---|---|
| Amicus dicitur quasi animi custos | 210 | 240 |
| Adam idem est quod homo | 351, 75 | 31, 75 |
| Anima hominis non est ex traditione | 51 | 31 |

Os três já tinham candidatos físicos. A nova leitura é evidência para pesquisar
outra faixa editorial, preservando também os candidatos e a leitura anteriores.
Esta conferência confirma a referência impressa, não confirma por si só cada
arquivo de destino. As leituras alternativas de outras versões podem estar erradas:
em PG043/474, por exemplo, Tesseract produz `428` onde o OCR atual traz `128`.

## Algoritmo reproduzível

Implementação: `tools/indexing/index_version_evidence.py`.

1. `read_page_versions` consulta apenas volume e página solicitados em
   `data/ocr_versions.db`, em modo somente leitura, com limite configurável de versões.
   Identificação de modelo e engine vem do registro de versão; `unknown` permanece
   desconhecido.
2. A identidade por volume/página permite comparar imagens recomprimidas. O hash
   da imagem é preservado como evidência. Exceções estruturais já conhecidas, como
   o tomo removido de PL020 e gerações de volumes substituídos, seguem a política
   de `history_page_identity`; gerações pendentes de revisão não são misturadas.
3. `audit_local_readings` recebe campos `owner_quote`, `reference_quote` e spans.
   Um span desatualizado pode ser realinhado se a citação literal for única no OCR
   atual. Alterações sem relação em outra parte da página não bloqueiam a comparação.
4. Cada campo é delimitado por flancos de três ou quatro tokens normalizados,
   únicos nas duas leituras. A janela alternativa tem extensão limitada. Comparar
   apenas um número repetido ou um nome isolado não estabelece o alinhamento.
5. Classifica concordância normalizada, divergência lexical, divergência numérica
   e falha de alinhamento. Preserva texto, spans e proveniência de cada alternativa.
   Não usa votação para escolher a versão correta. `not_aligned` não prova omissão.
6. O consumidor pode buscar a variante lexical dentro da faixa editorial esperada;
   uma variante numérica deve gerar uma faixa alternativa explicitamente identificada.
   O objetivo primário é sugerir arquivos OCR de páginas, não certificar parágrafos.

`read_page_versions` também serve à busca lexical em versões do **destino**: retorna
`text_content` apenas nas gerações admitidas, permitindo recuperar palavras ausentes
do OCR atual sem reescrevê-lo. As versões Tesseract registradas em `ocr_versions.db`
são utilizadas; o cache separado `data/tesseract.db` foi apenas inspecionado nesta rodada.

## Denominadores da investigação inicial

Comparação de todas as entradas cadastradas nessas duas páginas, com cinco versões
disponíveis por página. Uma comparação é um par **campo de referência × versão**.
Não são contagens de erros comprovados, e versões podem compartilhar sua origem.

| Página | Entradas | Comparações de referências | Concordantes | Não alinhadas | Divergências numéricas | Entradas distintas com divergência |
|---|---:|---:|---:|---:|---:|---:|
| PL167/921 | 125 | 625 | 326 | 252 | 47 | 27 |
| PG043/474 | 201 | 1.005 | 325 | 656 | 24 | 18 |

Os campos de lema/contexto produziram outras 90 e 47 comparações com divergência
lexical, respectivamente. Os três casos visuais acima foram selecionados após a
detecção de divergências; não estimam uma taxa global de erro nem precisão do mapa.

Teste focado: `.venv/bin/python -m pytest -q tests/test_index_version_evidence.py`.
Os testes incluem leitura sem alteração do histórico, limite de versões, identidade
de imagens recomprimidas, quarentena de geração substituída, flancos repetidos,
referência numérica isolada e realinhamento após alterações fora da citação.
