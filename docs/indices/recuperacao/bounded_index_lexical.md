# Índices: OCR divergente e busca lexical na faixa esperada

CLI: `scripts/audit_bounded_index_lexical.py`.
Campanha: `data/index_catalog/bounded_lexical_20261107_003/`.
Saída principal: `audit.sqlite`, independente do catálogo consolidado, com WAL.

## Objetivo e escopo

Recuperar e ordenar **arquivos OCR de páginas** quando o marcador numérico falta
ou quando a leitura do próprio índice pode estar errada. Spans do trecho são
evidência auxiliar, não requisito para disponibilizar a página candidata.

A entrada é o JSONL regenerável do localizador de numeração interna, com IDs,
lemas, referências e proveniência. Nesta campanha foram analisados:

- todos os **634** registros sem candidatos nas duas seções delimitadas de
  PL167 e PG043;
- **60** registros já vinculados, sorteados com seed 711, trinta por seção;
- **3** casos dirigidos de PL167/921, escolhidos após encontrar divergências.

Total: **697** registros. As comparações já vinculadas não são referências ouro.
Não extrapolar esta seleção para os 79.664 registros globalmente pendentes.
O banco de auditoria contém 1.960 pares registro–arquivo, envolvendo 434 arquivos
distintos. A conferência dos resultados verificou 1.201 spans lexicais nas leituras
correspondentes, incluindo 181 versões históricas. Isso verifica proveniência,
não correção semântica.

## O que os scripts fazem

`tools/indexing/bounded_index_audit.py` combina quatro etapas existentes/novas:

1. **Delimitação numérica independente da consulta.** Reutiliza o mapa por obra.
   Se o número não tiver candidato direto, procura os marcadores suportados
   imediatamente inferior e superior: diferença numérica até oito e união de
   até seis páginas físicas por faixa. Em PG043, o contexto anterior da edição
   paralela continua explícito. Não declara que o marcador omitido foi observado.
2. **Consulta lexical.** `bounded_lexical_match.py` normaliza caixa, diacríticos
   gregos e ligaturas latinas. Distingue exato, normalizado, fuzzy e parcial.
   Fuzzy exige mesmo alfabeto, palavras com pelo menos cinco letras, no máximo
   duas edições e similaridade mínima 0,8. Correspondência parcial exige ao menos
   dois termos informativos diferentes em até 32 tokens; palavras genéricas
   não bastam. A ordem pode variar nessa modalidade parcial.
3. **Histórico do índice.** `index_version_evidence.py` consulta até cinco versões
   por página em `ocr_versions.db`, readonly. Alinha cada campo por flancos de
   três/quatro tokens únicos, registrando modelo, engine, versão, citações e spans.
   Uma leitura numérica alternativa gera **outra faixa**, com proveniência própria.
   Não há votação nem substituição automática da leitura atual.
4. **Histórico do destino.** Quando a expressão inteira não aparece no OCR atual,
   pesquisa também as versões admissíveis da página. Os spans históricos estão
   vinculados à versão histórica, não ao texto corrente. Tesseract participa
   quando suas leituras estão cadastradas no histórico; não é necessário reexecutar OCR.

A identidade volume/página permite consultar imagens recomprimidas. Hashes são
proveniência. Exceções estruturais já documentadas seguem a função existente
`history_page_identity`, mantendo gerações incompatíveis fora da comparação.

Alterações anteriores ao verbete podem deslocar spans. A localização é refeita
pelo lema intacto, único, e pelo deslocamento da referência adjacente; não por
busca solta de um número repetido. Spans antigos e novos ficam registrados.

O ranking prefere expressão inteira a evidência parcial; dentro desta última,
considera cobertura, similaridade e proximidade dos termos. Os candidatos incluem
as alternativas sem correspondência lexical, com posição inferior. Não remover
um arquivo apenas porque um resumo editorial não aparece literalmente no corpo.

## Diagnósticos que a conferência visual distinguiu

| Caso | Situação | Tratamento |
| --- | --- | --- |
| PG043, 82 | Marcador 82 transcrito como 32 no destino | Faixa 81–84 e busca fuzzy |
| PG043, 174 | `βαρύφροτος` no índice OCR; impresso `βαρύφορτος`; marcador omitido no corpo | Fuzzy e termos em ordem diferente dentro da faixa |
| PG043, 176 / PL167, 181 e 190 | Conteúdo continua depois do arquivo que contém o marcador | Manter todos os arquivos da pequena faixa |
| PG043, 126 | Índice realmente imprime 126, mas expressão encontrada depois de 127 | Candidato lexical com discrepância editorial não esclarecida |
| PG043, lista `104, 174` | OCR correto; parser incorporou 104 ao lema | Sinalizar possível lista engolida e testar consulta sem o sufixo numérico |
| PL167, `Amicus dicitur quasi animi custos` | OCR lê 210; impresso 240 | Faixa alternativa sustentada pelo histórico e conferida na imagem |
| PL167, `Adam idem est quod homo` | OCR lê 351,75; impresso 31,75 | Preservar lista original e lista alternativa |
| PL167, `Anima hominis non est ex traditione` | OCR lê 51; impresso 31 | Faixa alternativa, sem reescrever fonte |

As três últimas referências **já possuíam links**. Portanto, acertar a localização
do número extraído não demonstra que esse número foi lido corretamente.

Detalhes com fontes e imagens:
[lacunas e segmentação](bounded_lexical_case_reviews.md) e
[divergências no índice](../../historico/2026/recuperacao/index_ocr_reading_case_reviews.md).
As fixtures JSON preservam as observações feitas pelos assistentes. Não constituem
revisão humana independente nem amostra cega para calcular precisão.

O detector do sufixo numérico no lema cria uma **variante de consulta** e uma
sinalização; ainda não reconstrói automaticamente a referência engolida `104`.
Datas e nomes numerados precisam permanecer como contraexemplos possíveis.

## Resultados da campanha

Entre os 634 registros inicialmente sem candidato:

| Resultado | Registros |
| --- | ---: |
| Arquivos delimitados por alguma leitura numérica | 461 |
| Expressão inteira exata | 27 |
| Expressão inteira normalizada | 9 |
| Expressão inteira fuzzy | 9 |
| Correspondência parcial de termos informativos | 292 |
| Faixa disponível, sem correspondência lexical | 124 |
| Sem faixa delimitada | 172 |
| Outra gramática necessária | 1 |

As quatro linhas lexicais somam **337**. Desses, **31** não tinham correspondência
usando somente a consulta atual, a referência atual e o OCR atual do destino.
As leituras numéricas históricas permitiram delimitar arquivos em seis casos
adicionais: 455 → 461. Os ganhos não são disjuntos e não devem ser somados.

Foram sinalizados **118 registros com divergência numérica entre versões** e
**145 com divergência lexical**, dentre os 634 pendentes. Isso não significa 118/145
erros comprovados. Há sete possíveis listas incorporadas ao lema, dentro de 22
registros com material numérico no proprietário textual.

Mediana de quatro arquivos por registro com faixa; máximo de onze. Cada faixa
é limitada, mas a união de referências múltiplas e leituras alternativas pode
exceder seis arquivos (22 registros nesta campanha).

Os resultados e o relatório são regeneráveis sem inferência. Nenhum OCR, banco
fonte ou vínculo do catálogo consolidado foi modificado. A auditoria acrescenta
um banco experimental pesquisável, contendo hipóteses e evidências. Não mede
Recall/Precision/MRR sem uma referência independente.

## Reprodução

```bash
python scripts/audit_bounded_index_lexical.py \
  --input data/index_catalog/scoped_body_links_20261107_002/results.jsonl \
  --plan docs/fixtures/scoped_body_numbering.json \
  --versions-db data/ocr_versions.db --target-history \
  --max-versions 5 --controls 30 --seed 711 \
  --include-item region-entry:2fa842f75c954ff0bd133e60db652d223828fdc02e52515c7ba245b997523b7f \
  --include-item region-entry:3b5edbf74b33b3c214ad41d7bb32e4d4a05f0d5364cec673399d26561d5f7b46 \
  --include-item region-entry:a422f94bc11fb52050ba12ca2c3d45dfb1e0d766c66b5653791d43f65163149b \
  --out data/index_catalog/bounded_lexical_nova_execucao
```

`--limit N` sorteia até N pendentes por perfil; zero seleciona todos. Omitir
`--include-item` remove os três casos dirigidos. Omitir `--versions-db` e
`--target-history` permite testar apenas os OCRs atuais.

Saídas: `audit.sqlite`, `results.jsonl`, `candidates.csv`, `summary.json`,
`index_history.jsonl`, `target_history_inventory.json`, `diagnostics.json` e
`report.md`. O banco mantém `evidence`, `candidates` e `metadata`. Cada candidato
aponta para os índices das faixas que o justificam e conserva suas leituras.

Para refazer somente o relatório, sem consultar OCR ou histórico:

```bash
python scripts/audit_bounded_index_lexical.py --report-only \
  --out data/index_catalog/bounded_lexical_20261107_003
```

Testes focados: `tests/test_bounded_index_audit.py`,
`tests/test_bounded_lexical_match.py`, `tests/test_index_version_evidence.py`.
Incluem as sete faixas conferidas, referências históricas com pontuação, fonte
deslocada por uma inserção anterior, consulta contaminada e correspondências
parciais compactas. Ainda não há recomposição geral de palavras hifenizadas nem
desfusão automática de palavras concatenadas pelo OCR.
