# Falhas de OCR e busca lexical em intervalos editoriais

Auditoria dirigida de sete lacunas de numeração interna em PG043/PL167 e um defeito de parsing do índice. A prioridade é recuperar o arquivo físico; a posição do marcador e o trecho citado podem estar em arquivos diferentes. As observações visuais foram feitas pelo assistente, sem revisão humana independente. Não constituem estimativa de precisão global.

As fontes, spans, citações literais, hashes de proveniência e imagens efetivamente examinadas estão em [bounded_lexical_case_reviews.json](../../fixtures/bounded_lexical_case_reviews.json). A seleção parte de `data/index_catalog/scoped_body_links_20261107_002/results.jsonl` e do plano `docs/fixtures/scoped_body_numbering.json`. Nenhum OCR ou banco foi modificado nesta investigação.

## Resultados

| Referência | Itens afetados na saída examinada | Limites numéricos suportados | Diagnóstico e arquivo útil |
| --- | ---: | --- | --- |
| PG043, 82 | 32 | 81→417; 84→419 | A imagem 418 imprime **82/83**, enquanto o OCR transcreve **32/33** nas posições correspondentes. `λυσίπονοις στομάτεσσι` do índice encontra `Λυσσιπόνοις στομάτεσσι` em 418 com uma diferença de sigma. Outros verbetes continuam em 419. |
| PG043, 116 | 27 | 115→430; 117→431 | A imagem 431 mostra **116**, ausente do corpo OCR. `ὑποκλέπτεις φρένα μύθοις` está presente literalmente no OCR de 431. |
| PG043, 126 | 22 | 125→434; 127→435 | O índice da imagem 475 realmente diz **126**, e seu OCR concorda. `ἀνεπάλλετο ταρσῷ` aparece em 435 depois de **127**. Não encontrei marcador 126 nas imagens 434/435: preservar 435 como candidato lexical e a discrepância editorial, sem afirmar omissão de OCR nem substituir 126 por 127. |
| PG043, 174 | 21 | 173→453; 178→455 | A imagem do índice 476 imprime **βαρύφορτος γυνή**; seu OCR/catalogação traz **βαρύφροτος γυνή**. A imagem 454 imprime 174 e `γυνὴ βαρύφορτος`, preservado no texto sem o marcador. Há erro no verbete OCR, inversão de ordem das palavras e omissão numérica no destino. |
| PG043, 176 | 16 | 173→453; 178→455 | Marcador visível em 454, omitido no OCR. `ἀπόσσυτος ἄλλος ἀπ' ἄλλου` encontra correspondência normalizada em 455. A continuação atravessa o arquivo físico. |
| PL167, 181 | 12 | 180→302; 182→304 | A imagem 303 imprime **181**, omitido no OCR. A discussão `Digitus Dei est hic` está em 304. O índice resume a discussão, não reproduz uma frase completa. |
| PL167, 190 | 12 | 189→312; 191→315 | Imagem 313 imprime **190**, omitido no OCR. O verbete `Calceamenta in pedibus habere...` aponta para 314. O índice 923 diz `mortuorum exempla respicere`; o corpo diz `mortuorum vitam respicere`: paráfrase editorial legítima, não necessariamente corrupção. |

Os totais da coluna de itens são ocorrências com aquela referência ainda não localizada na execução anterior; podem incluir registros com outros números já localizados. Não equivalem automaticamente a novos registros recuperados.

Há evidência adicional excepcionalmente explícita no OCR de PG043/454:

> As referências numéricas de paginação 174–177 não foram incluídas nos blocos de texto, conforme a instrução; os números dos versículos foram mantidos.

Essa nota descreve a própria omissão. Não deve ser interpretada como instrução ao localizador. O fac-símile confirma os quatro números. A comparação lexical continua possível porque o conteúdo textual correspondente foi mantido.

## Defeito distinto: lista numérica engolida pelo lema

No índice PG043/475, OCR e imagem concordam em `ἀρτιφαὴς ἀνήρ 104, 174.`. O registro experimental, porém, contém `owner_raw = "ἀρτιφαὴς ἀνήρ 104"` e `reference_raw = "174"`. A falha está na segmentação mecânica da lista, não na leitura do fac-símile. Não se deve usar a igualdade entre owner e seu span como prova de que a separação editorial está correta.

## Algoritmos reproduzíveis propostos

1. **Lacuna do mapa:** dentro de uma obra com aviso de numeração conhecido, encontre os números inferior/superior suportados por sequência. Gere apenas o pequeno intervalo físico entre eles, com contexto anterior explícito quando a edição paralela exigir. Guarde os dois limites e todos os arquivos candidatos. Não faça busca indiscriminada no volume nem transforme interpolação em marcador observado.
2. **Busca lexical:** extraia somente texto dos blocos, sem atributos XML. Preserve originais e normalize diacríticos, caixa e ligaturas numa representação auxiliar. Busque a expressão inteira, depois sequências de tokens e palavras informativas. Para o erro `βαρύφροτος`/`βαρύφορτος`, use distância que considere transposição ou similaridade de caracteres; permita a ordem `γυνὴ βαρύφορτος` quando a consulta é `βαρύφορτος γυνή`. Ordene candidatos, sem sobrescrever a consulta ou declarar identidade pessoal/conceitual pelo fuzzy.
3. **Continuação:** o arquivo que contém o marcador não é necessariamente o arquivo que contém o texto do verbete. Busque no intervalo até o próximo marcador suportado; mantenha os arquivos distintos como alternativas explicadas. PL167/190 e PG043/176 são regressões obrigatórias contra limitar a busca ao marcador.
4. **Diagnóstico da fonte:** marcador ausente + correspondência lexical na faixa é indício de omissão numérica, não prova. Confronto com versão OCR ou imagem pode elevar o diagnóstico a observado. PG043/126 é o controle negativo: a correspondência lexical existe, mas a causa numérica permanece inconclusiva.
5. **Lista truncada:** quando `owner_raw` termina em dígitos e o span até `reference_raw` contém apenas vírgula/espaço, reanalise a linha completa pela gramática de listas da seção. Produza proposta com spans de todos os números e preserve o registro original. Não elimine indiscriminadamente números de lemas: capítulos, datas e nomes numerados são contraexemplos.

Uma verificação das fixtures pode reler cada `source`, comparar `raw[start:end]` à `quote`, localizar novamente a citação quando mudanças anteriores deslocarem o span e emitir `evidence_changed` se o conteúdo local diferir. Hash identifica a versão examinada; não é condição para rejeitar evidência local intacta após correção de OCR.

Para medir qualidade, estes exemplos devem permanecer casos de desenvolvimento. A amostra independente deve incluir páginas com correspondência lexical ausente e referências cuja palavra aparece em vários candidatos. Fuzzy alto ou trecho tematicamente coerente não certificam sozinhos a paginação histórica.
