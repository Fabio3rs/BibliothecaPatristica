# Uma seção onomástica, da fonte aos destinos: PO015

2026-11-06. Resultado vigente: `data/index_catalog/po015_names_002/`.
CLI: `scripts/catalog_po015_names.py`.

## O que esta avaliação responde

Há progresso demonstrável na representação e ligação desta seção, mas ainda
não há demonstração de completude e acerto global dos índices da Bibliotheca.
Os 273.103 grupos do levantamento global misturam famílias editoriais e estados
de qualidade; não podem ser apresentados como verbetes onomásticos concluídos.
A repetição da mesma seleção global realmente não adicionou resultados.

O teste vertical reaproveita o parser PO e o mapa do fascículo existentes. Não
introduz outra arquitetura de descoberta, não chama modelos nem modifica o site
ou o banco principal. O produto é um catálogo local, pesquisável em SQLite e
navegável em Markdown, com exportações JSON/CSV e a fila finita de pendências.

## Seção e denominador visual

Escolhida a **TABLE DES NOMS PROPRES**, de *Les Trophées de Damas*, PO XV/2.
Ao contrário do índice misto de nomes e assuntos de PL104, esta seção tem função
onomástica explicitamente declarada e apenas três páginas de índice.

O assistente abriu os fac-símiles296–300 e contou inícios de entradas nas três
páginas297–299, antes de consultar as contagens do parser:

| Arquivo físico | Coluna esquerda | Coluna direita | Novas entradas |
|---|---:|---:|---:|
| 297 | 32 | 25 | 57 |
| 298 | 38 | 39 | 77 |
| 299 | 16 | 5 | 21 |
| Total | 86 | 69 | 155 |

296 termina a tabela bíblica;297 abre o índice de nomes;299 termina em Oseias;
300 é sumário de obras/seções. A entrada de Isaías no fim de297 continua no
topo de298 antes de Esaú; não é uma nova entrada.

A nota de297 exclui nomes dentro de citações bíblicas. Logo, a ausência de um
nome bíblico neste índice não pode ser medida contra todo o texto da obra.

A nota da tabela anterior, em293, declara referências às páginas do fascículo.
Esse aviso não é artificialmente atribuído à tabela de nomes. O uso de página
do fascículo + linha nesta seção também foi verificado nos pares nome/destino
descritos abaixo. A paginação contínua do volume e o sufixo físico continuam separados.

**A contagem155 não é uma certificação de todas as grafias e referências.**
É um denominador de inícios de entradas, conferido pelo assistente. Não houve
revisão humana externa, e esta não é uma avaliação cega.

## Resultado antes/depois sobre as mesmas entradas

Baseline: `global_targets_20261106_002`, usando sua seleção explícita de runs.

| Medida | Antes | Agora |
|---|---:|---:|
| Entradas da seção | 155 | 155 |
| IDs preservados | — | 155 |
| Entradas adicionadas/removidas | — | 0/0 |
| Nomes OCR modificados | — | 0 |
| Continuação de Isaías ligada à entrada | 0 | 1 |
| Grupos página/linhas com arquivos candidatos | 0 | 313 |
| Entradas com algum destino candidato | 0 | 128 |
| Entradas com todos os seus grupos materiais mapeados | 0 | 114 |

O ganho foi ligar e interpretar a extração existente, não aumentar artificialmente
a quantidade de verbetes. Antes havia155 grupos correspondentes aos sufixos
inteiros das entradas,154 bloqueados por notação/segmentação. Agora há377 grupos
por página/linhas, incluindo um grupo ainda ambíguo. **Os dois denominadores
de grupos não podem ser subtraídos como se fossem referências novas.**

- 285 grupos usam o mapa mecânico do fascículo.
- 28 adicionais usam três marcadores de página conferidos diretamente nas imagens:
  79→arquivo257,109→287 e113→291.
- 63 grupos ainda não têm marcador elegível.
- Um grupo permanece com notação ambígua: `33, 14, 34, 8`, sob Χριστός.
- Sete pares específicos nome→arquivo foram conferidos visualmente, incluindo
  o nome no corpo grego e sua tradução. Essa confirmação não se propaga a todas
  as referências que compartilham o mesmo número de página.

O número19 aparece no índice, e o prologue/Damasco/Constantino está no arquivo197,
mas a imagem não traz página impressa. O caso foi documentado e ficou pendente
na camada numérica, sem inferir19 a partir do sufixo197.

## Evidência de atribuição e destinos

Referência fixa em `docs/data/po015_names_visual_review_v1.json`, vinculada por
hash às imagens e OCRs. Seleção dirigida de desenvolvimento, não amostra estatística:

- Nove entradas,27 grupos esperados de página/linhas; os nove conjuntos coincidem
  com a leitura visual registrada, inclusive os13 grupos de Isaías entre páginas.
- A referência interna `cf. Πτολεμαῖος 9ᵃ` não gera uma página9. O ordinal entre
  parênteses em nomes de Ptolomeus também permanece parte da identificação.
- `98, 11, 12` é página98, linhas11 e12; não três páginas.
- `74. 10` e `79 10` conservam sua pontuação original na interpretação de página/linha.

| Nome no índice | Referência | Arquivo de destino | Conferência |
|---|---|---:|---|
| Aaron | 79,10 | 257 | Aaron junto de Or, linha grega10 e tradução |
| Abraham | 76,1 | 254 | Nome na primeira linha grega e tradução |
| Ptolomeu também chamado Alexandre | 98,10 | 276 | Nome na linha grega10 e tradução |
| Sabellius | 109,13 | 287 | Nome na linha grega13 e tradução |
| Sabellius | 113,3 | 291 | Nome na linha grega3 e tradução |
| Phouskon/Physcon | 98,9 | 276 | Nome na linha grega9, variante de grafia preservada |
| Or | 79,10 | 257 | Nome junto de Aaron e tradução |

Todos são pares positivos desta revisão dirigida. Não apresentar7/7 como precisão
estimada da seção. O campo `human_reviewed` continua falso. O usuário pode revisar
essas mesmas evidências para construir uma referência humana independente.

## Conservação e limites de qualidade

Nos blocos de texto principal das três páginas,4.091 caracteres não brancos foram
contabilizados:4.012 em fragmentos de entradas e79 na nota editorial. Zero caracteres
residuais e zero sobreposições nesse domínio. Isso mede conservação do OCR disponível,
não fidelidade do OCR ao impresso. Cabeçalhos, rodapés e metacomentários XML ficam fora
desse denominador de conteúdo principal.

Pelo menos quatro divergências de lema foram registradas sem sobrescrever o OCR:
`Δαρεῖος λλος`, `Ζαχρίας`, `Ἠσαας` e `Μωϋσς`. As propostas de leitura ficam separadas
em `reading_proposal`. Outras grafias ainda não foram certificadas individualmente.
Os377 grupos incluem um composto não interpretado; não são uma contagem independente
de todas as referências impressas.

O catálogo continua com `import_ready=false`. Ter114 entradas com todos os grupos
mapeados não significa que114 entradas tenham toda a transcrição/atribuição certificada.
O protótipo multimodal `literal-v1` já existe e foi executado anteriormente; a lacuna
é submetê-lo a este mesmo tipo de avaliação por seção e preservar a comparação.

## Reprodução e uso

```bash
python scripts/catalog_po015_names.py \
  --baseline data/index_entry_parser/global_targets_20261106_002 \
  --out data/index_catalog/po015_names_proxima
```

Saída nova obrigatória. Reutiliza `entry_parser_po.parse_po_page`, os blocos OCR
existentes e `build_header_series`/`locate_header`. A rotina local interpreta a
gramática desta seção, reconstrói a continuação revisada e exporta os mesmos registros.
Qualquer alteração em uma fonte/imagem revisada exige revalidar o registro de revisão;
hashes não são atualizados automaticamente para aceitar decisões antigas.

- `catalog.md`: todos os nomes, fonte OCR, fac-símile e destinos clicáveis.
- `catalog.sqlite`: tabelas `entries`, `refs`, `targets` e busca FTS5 `names_fts`, WAL.
- `entries.json`: objetos completos com fragmentos, referências e qualidade separada.
- `references.csv`: uma linha por grupo de referência, incluindo pendências.
- `coverage.json`, `sample_checks.json`, `baseline_comparison.json`, `summary.json`.
- `review.json`, `manifest.json`: decisões explícitas e proveniência.

Exemplo de busca local sem acentos gregos:

```sql
SELECT entry_id, name_raw FROM names_fts WHERE names_fts MATCH 'αβρααμ';
```

51 testes passaram, incluindo as regressões PO existentes. Os155 conjuntos de
fragmentos e377 spans de referência foram conferidos contra os arquivos originais;
todos os destinos exportados existem. Busca FTS, `quick_check` e chaves estrangeiras
do SQLite foram verificados. Nenhuma mutação de banco principal ou OCR.

## Critério para a próxima rodada

Permanecer nesta seção antes de ampliar: tratar os63 grupos sem marcador
(18 números editoriais), decidir o grupo ambíguo de Χριστός, revisar as grafias
e ampliar uma amostra independente dos pares nome/destino. Cada rodada deverá
comparar os mesmos155 registros e explicitar quantos vínculos foram acrescentados,
retirados, confirmados visualmente ou deixados pendentes. Nenhuma nova campanha
global é necessária para demonstrar esse ganho.

## Auditoria lexical dos destinos existentes

A rodada seguinte está em [po015_names_lexical_audit.md](po015_names_lexical_audit.md).
Examina os mesmos313 grupos com destino em72 arquivos:253 têm algum apoio lexical,
dos quais15 apenas o núcleo do nome;60 ficam sem correspondência. Não acrescenta
ligações nem modifica este catálogo. A revisão de oito pares sorteados sustenta
seis positivos e explica duas ausências lexicais em arquivos corretos. Grafia,
identidade e linha editorial continuam separadas da presença textual.
