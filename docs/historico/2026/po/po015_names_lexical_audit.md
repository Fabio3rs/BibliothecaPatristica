# PO015: paginação candidata e evidência lexical

Avaliação limitada à seção onomástica de *Les Trophées de Damas*. Usa o catálogo
`data/index_catalog/po015_names_002/` sem modificar entradas, referências,
destinos, OCR ou bancos existentes. Execução vigente:
`data/index_catalog/po015_lexical_002/` (`_001` foi a primeira execução de desenvolvimento;
não somar as duas). Não há chamadas a embeddings, Jev ou outra API.

## Resultado sobre o mesmo denominador

O catálogo tem 155 entradas e 377 grupos materiais, incluindo um composto ainda
ambíguo. Esta avaliação examina **os 313 grupos que já possuem destino**, distribuídos
por 72 arquivos. Não resolve os outros 64 e não mede recall global do índice.

| Melhor correspondência | Rótulo completo em tokens | Apenas núcleo do nome | Total |
|---|---:|---:|---:|
| Exata, preservando caixa e acentos | 74 | 9 | 83 |
| Normalizada | 88 | 2 | 90 |
| Fuzzy conservadora | 76 | 4 | 80 |
| Ausente | — | — | 60 |
| Total | 238 | 15 | 313 |

Há apoio lexical em 253/313 grupos (80,8%); 238/313 (76,0%) têm todos os tokens
do rótulo, incluindo correspondências fuzzy. Isso **não é taxa de acerto dos
destinos**. Correspondência de núcleo deixa qualificadores sem apoio; nem a
correspondência completa certifica identidade histórica, atribuição ou leitura.

Flags sobrepostas: 56 grupos com várias ocorrências igualmente classificadas,
34 com núcleo compartilhado por várias entradas, 15 sem os qualificadores,
26 cujo lema já possui divergência OCR conhecida, 21 com nome curto e fuzzy
desabilitado. Em 252 grupos a melhor evidência é do corpo grego; em um é do
aparato (`Μωϋσς`, 37,13 → `Μωυσῇ`). A busca nas notas não acrescentou outro grupo
exclusivo nesta execução. Traduções foram indexadas, mas não se inventaram
equivalências gregas/francesas para aumentar a contagem.

**Ganho desta rodada:** 313 relações candidatas passaram a ter diagnóstico lexical,
spans, snippets e ambiguidades consultáveis. **Novas ligações: zero.** Nenhum
registro foi promovido. Sete pares anteriormente verificados continuam representados;
suas classificações foram 2 exatas, 3 normalizadas e 2 fuzzy.

## Implementação e limites

`scripts/audit_po015_names_lexical.py` reutiliza `editorial_ocr_blocks.blocks`,
os hashes e os objetos do catálogo. Verifica hashes das fontes e destinos antes
e depois da execução; OCR alterado exige reconstrução do catálogo, não reutilização
silenciosa de decisões antigas. A saída deve ser um diretório novo.

- Tokens preservam offsets e texto original, inclusive acentos decompostos.
- A representação de busca decompõe Unicode, remove diacríticos, aplica caixa
  uniforme, normaliza sigma e ligaturas. A decomposição precede o casefold para
  não converter iota subscrito em uma letra artificial na consulta.
- Exata significa igualdade dos tokens consecutivos, não igualdade de pontuação
  ou espaçamento. Números parentéticos que enumeram Ptolomeus não são consultados
  como palavras; qualificadores lexicais continuam necessários.
- Fuzzy usa Levenshtein, máximo de duas edições, similaridade mínima 0,8 e tokens
  com pelo menos cinco letras, no mesmo alfabeto. Não é um lematizador grego.
- Falhando o rótulo completo, procura o primeiro token, mas registra explicitamente
  `head_only`/`qualifiers_not_matched`. Não funde pessoas por nome parecido.
- Cada acerto tem arquivo, hash, bloco, papel textual, span original e snippet.
  Cabeçalhos e comentários XML externos aos blocos não contam como corpo.
  Markup aninhado não suportado provoca abstenção explícita, sem pesquisar tags.
- A identificação de corpo grego e tradução paralela usa `script` do XML nesta
  seção bilíngue. `latino` indica escrita latina, não idioma latim. Esses rótulos
  vêm do OCR e não certificam layout; blocos mistos ficam separados em `other`.

O SQLite experimental usa WAL, tabelas `pages`, `passages`, `evidence`, FTS5
`pages_fts` com campos originais/normalizados por papel (corpo, paralelo, notas,
aparato e outros), além de inícios de notas explicitamente numeradas. Estes últimos
são primeiras palavras, não entidades extraídas. `pages_trigram` indexa substrings
normalizadas para inspeção adicional.

A busca FTS pelo rótulo completo recupera 162 grupos nos destinos candidatos,
igual ao total de correspondências completas exatas + normalizadas. O ganho não
vem de BM25 transformar uma leitura ruim em correta: FTS organiza a recuperação;
fuzzy e validação de tokens são etapas diferentes. A classificação principal
percorre os tokens apenas das páginas já candidatas, sem escolher destino por BM25.

Conforme a [documentação oficial do FTS5](https://www.sqlite.org/fts5.html),
`unicode61` trabalha com tokens; `trigram` com substrings, e consultas menores que
três caracteres não produzem correspondências trigram. Isso não implementa distância
de edição. `porter` é voltado ao inglês e não foi usado. A normalização explícita
do grego evita depender da remoção de diacríticos latinos do tokenizer.

## Janelas e linhas

234 grupos têm algum acerto cuja posição em linhas OCR gregas coincide com um
dos números solicitados. **Esse número é diagnóstico, não certificação de linha.**
O OCR pode recompor quebras, incluir margens ou dividir o texto em blocos. O script
registra os ordinais apenas para orientar revisão e conserva `line_status` não
certificado. Também não confunde presença em uma das linhas com verificação de
todas as ocorrências de um grupo como `63,3,5`.

Uma próxima etapa pode calibrar janelas com os números marginais realmente
impressos, em vez de tomar o décimo newline como a linha editorial 10. Para achar
o arquivo físico, tal calibração é complementar, não bloqueante.

## Conferência visual sorteada

Seed 20261106; dois grupos por método, excluídos os sete pares anteriormente
verificados. Foram abertos os seis fac-símiles de destino 204, 236, 241, 266, 276
e 278 e os dois de índice 297/298. Registro com hashes em
`docs/data/po015_lexical_visual_review_v1.json` e `visual_review.json` da execução.
A seleção é nova e estratificada, mas **não é avaliação cega nem revisão humana
externa**. Não usar oito casos para anunciar precisão da seção.

| Nome / referência | Arquivo | Observação no impresso |
|---|---:|---|
| Ἕλληνες 88,13 | 266 | Nome na linha 13; acerto exato sustentado. |
| Μωϋσς 63,3,5 | 241 | Moisés nas duas linhas; igualdade OCR parcial repete uma grafia defeituosa do índice. |
| Ἰσραὴλ 58,4 | 236 | Israel na linha 4; normalização recupera a variação de acento. |
| Ὀκταύιος 98,14 | 276 | Octávio na linha 14 junto de César/Augusto. |
| Λαγοῦς 98,7 | 276 | Nome impresso na linha 7; OCR perde sigma final. |
| Πτολεμαῖος ὁ Λαγοῦς (1) 98,7 | 276 | Qualificador distingue o Ptolomeu; fuzzy encontra a leitura OCR truncada. |
| Ἕλληνες 100,5 | 278 | Falso negativo lexical: singular Ἕλλην, também presente no OCR. |
| Ἰώβ 26,8 | 204 | Falso negativo lexical: impresso tem Ἰώβ, OCR apenas ὼβ; tradução conserva Job. |

Seis positivos lexicais foram sustentados; as duas ausências também apontam para
arquivos corretos. Nenhuma regra de matching foi afrouxada depois da conferência.
Os resultados mecânicos originais permanecem iguais, com a revisão em outra camada.
O caso Moisés demonstra que paginação e conteúdo fornecem evidências distintas,
mas dois textos OCR não são necessariamente evidências estatisticamente independentes
de fidelidade ao impresso.

## Reprodução e consulta

```bash
python scripts/audit_po015_names_lexical.py \
  --catalog data/index_catalog/po015_names_002 \
  --seed 20261106 --sample-size 2 \
  --out data/index_catalog/po015_lexical_proxima
```

Saídas: `lexical.sqlite`, `evidence.json`, `evidence.csv`, `summary.json`,
`manifest.json`, `report.md` e amostra pendente `review_sample.json`. A CLI não
marca uma amostra como revisada automaticamente. O arquivo `visual_review.json`
desta execução foi registrado após abrir as imagens.

```sql
SELECT p.file, bm25(pages_fts) AS score
FROM pages_fts JOIN pages p ON p.id=pages_fts.rowid
WHERE pages_fts MATCH 'body_norm : "ααρων"'
ORDER BY score;

SELECT method, count(*) FROM evidence GROUP BY method;
```

60 testes focados passaram: catálogo, auditor lexical, parser PO e mapas PO.
Incluem grego politônico, spans, nomes curtos, homônimos/qualificadores,
normalização FTS, limites do trigram, rejeição de fonte obsoleta e preservação
dos arquivos de entrada. Não há mutação do banco principal.

## Prioridade resultante

1. Manter os 15 acertos de núcleo na fila de desambiguação; não apresentá-los
   como identidades confirmadas.
2. Agrupar as 60 ausências por flexão, palavra curta, corrupção OCR e expressão
   composta. Nesta amostra, ambos os negativos ainda têm explicação lexical.
3. Acrescentar variantes documentadas em campo separado, com procedência;
   não executar substituições globais nem ampliar indiscriminadamente o fuzzy.
4. Se restarem alternativas reais de arquivo ou passagem, embeddings podem
   ordená-las. Jev pode avaliar relevância contextual. Nenhum dos dois certifica
   número editorial, grafia ou associação original da referência ao nome.
5. Retomar em tarefa separada os 63 grupos sem marcador e o composto ambíguo.
   Este experimento mede apoio aos destinos existentes; não deve ser somado como
   ganho de localização à recuperação futura dos cabeçalhos.

## Complemento: leituras alternativas em ocr_versions.db

A primeira auditoria acima consultou apenas os arquivos atuais em `teste/`.
Foi acrescentada a opção `--versions-db`, reutilizando a conexão readonly do
projeto (`mode=ro` e `PRAGMA query_only=ON`) e uma transação de leitura consistente.
Execução vigente deste complemento:
`data/index_catalog/po015_lexical_versions_002/`.

Nas 60 referências anteriormente sem correspondência, distribuídas por34 arquivos,
foram encontrados141 registros históricos:34 idênticos ao texto do catálogo e107
leituras alternativas pesquisadas. Todos corresponderam ao hash do fac-símile
local e tiveram o hash do texto verificado. Não há escolha de uma versão inteira
como vencedora, votação entre modelos, junção de tokens entre versões ou reparo do OCR.

| Resultado adicional | Grupos |
|---|---:|
| Evidência exata em alguma versão | 2 |
| Evidência normalizada | 3 |
| Evidência fuzzy | 7 |
| Ainda sem correspondência | 48 |

Dos12 grupos com evidência adicional,11 cobrem o rótulo completo em tokens e um
somente o núcleo (`Ἠλιοῦ`, sem o qualificador). São pistas de leitura, não12
novos destinos certificados. Exemplos reproduzíveis no histórico:

- Isaac,46,1: versão1230711, Tesseract `migne`, preserva `Ἰσαὰκ`.
- Ochus,98,4: versão1231317, Tesseract `migne`, preserva `Ὄχος`.
- Sinai,39,6: versão1230609, Tesseract `migne`, preserva `Σινά`.
- Miqueias,50,12: versão8270, Tesseract multilíngue, preserva `Μιχαῖας`.

`is_current` do banco não equivale necessariamente ao arquivo atual em `teste/`;
a equivalência é decidida pelo hash do texto. Leituras antigas Tesseract em texto
puro são pesquisadas com papel `unsegmented`, sem alegar separação de corpo,
tradução, notas ou linhas. Sinais isolados `<` e `>` do OCR não são automaticamente
interpretados como XML; tags reconhecíveis não suportadas provocam abstenção.

```bash
python scripts/audit_po015_names_lexical.py \
  --catalog data/index_catalog/po015_names_002 \
  --versions-db data/ocr_versions.db --version-scope absent \
  --sample-size 2 \
  --out data/index_catalog/po015_lexical_versions_proxima
```

`--version-scope all` pesquisa o histórico dos313 grupos já mapeados, permitindo
investigar também leituras alternativas dos acertos; não varre o corpus inteiro.
Saídas adicionais: `version_inventory.json`, `version_evidence.json`,
`version_summary.json` e snapshots em `version_sources/`. Cada acerto conserva
ID da versão, engine/modelo, hashes, span e snippet no próprio snapshot.

Os nomes consultados continuam sendo os do catálogo: esta rodada **não** extrai
automaticamente novos lemas das versões históricas do índice. Também não pesquisa
o banco separado `tesseract.db`; as leituras Tesseract acima já estão armazenadas
em `ocr_versions.db`. A revisão visual das oito referências da etapa anterior não
é propagada para todas as novas correspondências históricas.

62 testes focados passaram após a extensão, incluindo exclusão de imagem diferente,
hash inconsistente, texto idêntico, preservação de spans de texto puro e verificação
de que o banco de histórico de teste permanece inalterado.

### Atualização da política de versões (v2)

A restrição descrita acima para imagem com hash diferente foi removida. A busca
usa o cadastro de volume/página física mesmo quando a imagem foi recomprimida ou
não está disponível localmente. `page_identity` distingue identidade de bytes
comprovada de associação pelo cadastro; hashes diferentes não provam páginas
editoriais diferentes. O hash do texto ainda é conferido para preservar spans.
A política é compartilhada com a auditoria global, documentada em
`docs/indices/catalogo/global_index_lexical_versions.md`, inclusive exceções estruturais do corpus.
As contagens anteriores permanecem como resultados da execução v1.
