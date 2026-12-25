# Destinos por numeração interna: PL167 e PG043

Campanha: `data/index_catalog/scoped_body_links_20261107_002/`.
Código: `scripts/recover_scoped_body_links.py` e
`tools/indexing/scoped_body_numbering.py`.
Plano preservável: [scoped_body_numbering.json](../../fixtures/scoped_body_numbering.json).

## Finalidade e resultado

A unidade principal de localização é **o arquivo OCR da página**. Localizar o
parágrafo é opcional. Spans de números no corpo documentam a evidência do mapa;
não afirmam que o trecho do verbete esteja precisamente naquele span.

| Escopo | Antes sem arquivo candidato | Ganharam candidatos | Continuam sem candidato |
| --- | ---: | ---: | ---: |
| PL167, índice de Rupert, físicos 921–940 | 2.781 | 2.300 | 481 |
| PG043, índice de Nono, físicos 474–484 | 2.148 | 1.995 | 153 |
| Total das duas seções | 4.929 | 4.295 | 634 |

Foram geradas 9.820 relações registro–arquivo. Dos 4.295 registros contemplados,
4.243 têm candidatos para todos os números interpretados; 52 têm números ainda
sem candidato. Isso mede disponibilidade de candidatos, não precisão editorial,
Recall@K, completude do índice ou quantidade de verbetes impressos únicos.

No catálogo global: 378.043 registros; com candidato físico, 294.084 → 298.379;
sem candidato, 83.959 → 79.664; relações registro–arquivo, 792.801 → 802.621.
O banco principal e os OCRs não foram alterados.

## Origem das regras

PL167/921 anuncia `INDEX RERUM AC VERBORUM`, do primeiro volume de Rupert,
e explica: **Revocatur lector ad numeros crassiores textui insertos.**
O corpo delimitado é 104–920; a abertura da obra está em 104.
PG043/474 anuncia `INDEX AD NONNI PARAPHRASIN` e explica:
**Revocatur Lector ad numeros grandiores textui insertos.**
O corpo delimitado é 388–473, começando na abertura da paráfrase de Nono.

Não se trata da numeração corrente dos cabeçalhos. PG043 também imprime números
de versículos; a mesma sequência curta pode reaparecer em páginas diferentes.
Os perfis têm limites por obra e âncoras visuais para reduzir essa confusão.
A seleção dos registros usa o ID da seção, incluindo a página mista 484 apenas
para os registros pertencentes à seção de Nono.

| Evidência visual | Arquivo de imagem | Constatação |
| --- | --- | --- |
| Aviso PL167 | `teste/PL167/images/PL167-921.png` | Remissão aos números maiores no texto |
| Âncora PL167 | `teste/PL167/images/PL167-450.png` | Número 308; capítulo sobre a morte de Aarão |
| Aviso PG043 | `teste/PG043/images/PG043-474.png` | Convenção do índice de Nono |
| Âncora PG043 | `teste/PG043/images/PG043-393.png` | Número maior 14, distinguível dos versículos |
| Âncora PG043 | `teste/PG043/images/PG043-412.png` | Número maior 64 |
| Âncora PG043 | `teste/PG043/images/PG043-430.png` | Número maior 114 |
| Conferência posterior | `teste/PL167/images/PL167-588.png` | Número maior 431 |
| Conferência posterior | `teste/PL167/images/PL167-799.png` | Número maior 620 |
| Conferência posterior | `teste/PG043/images/PG043-407.png` | Número maior 52; há ocorrências de versículo 52 em outra página |
| Conferência posterior | `teste/PG043/images/PG043-439.png` | Números maiores 136, 137, 138 e 139 |

Revisor: assistente, por inspeção visual; **não** referência humana independente.
As quatro conferências posteriores derivam de amostra com seed 711 sobre os
resultados ordenados por ID; confirmam marcadores, não todos os assuntos dos
verbetes. A amostra completa de três registros por perfil pode ser reproduzida
com `random.Random(711).sample(registros_com_candidatos_do_perfil, 3)`.
PG043/405 e /407 ilustram por que alternativas numéricas não devem ser apagadas:
52 aparece como versículo em 405 e como paginação maior em 407.

O plano guarda caminhos reais dos OCRs correspondentes, citações locais,
hashes de origem e de imagens, intervalos físicos e parâmetros. Os hashes são
proveniência; uma mudança alheia à citação não invalida uma âncora. Alteração
da própria citação ou desaparecimento da fonte exige rever esse perfil.

## Algoritmo e incertezas

1. Ler somente os intervalos de corpo das duas obras, no OCR atual.
2. Extrair números dos blocos `texto_principal`, preservando spans originais.
   Cabeçalhos, notas e atributos XML não entram como marcadores.
3. Restringir candidatos pela ordem física relativa às âncoras e aplicar o
   detector existente de sequência numérica: sete nós, diferença numérica até
   dois e distância física até três. Não interpolar números ausentes.
4. Interpretar apenas listas arábicas simples delimitadas por vírgula/ponto e
   vírgula, com ponto final opcional. Preservar intervalos, tomos, `ibid.` e outras
   notações como pendências para gramáticas próprias.
5. Conferir referência e proprietário nos spans da fonte atual. A igualdade do
   hash do arquivo inteiro não é exigida. Não corrigir ou recombinar verbetes.
6. Oferecer até quatro arquivos de marcador por número. Acrescentar a janela
   até o marcador seguinte quando única e curta (até quatro páginas, incluindo
   as pontas). Em PG043, incluir também uma página anterior como contexto da
   disposição paralela grego/latim, respeitando os limites da obra.
7. Unir os arquivos de todos os números da referência, sem apagar números ainda
   não localizados. Ordenar páginas com marcador antes do contexto adicional;
   os scores 0,72/0,52 são prioridades convencionais, não probabilidades.

Uma referência pode produzir vários arquivos. A presença de candidatos não
certifica a atribuição do número ao lema: persistem exemplos de lemas concatenados
na extração de origem. O campo `certified=false` permanece, assim como
`localization_level=ocr_page_file` e `passage_verified=false`.

As pendências incluem ausência de marcador em sequência suportada e números
com mais de quatro alternativas. Isso não prova omissão do OCR: pode haver
erro de leitura, fragmentação da sequência ou numeração de outro tipo.
Nesta campanha não houve inferência, consulta às versões antigas nem correção
de fonte. PL062 possui aviso semelhante, mas a delimitação de seus dois tomos
deve ser resolvida antes de reutilizar um mapa único de volume.

## Reexecutar e incorporar

```bash
python scripts/recover_scoped_body_links.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --plan docs/fixtures/scoped_body_numbering.json \
  --out data/index_catalog/scoped_body_links_nova_execucao
```

O comando abre o catálogo em **readonly** e escreve apenas o diretório novo:
`relations.sqlite` (WAL), `results.jsonl`, `summary.json`, cópia do plano e
inventários de fontes por perfil. Processa todos os registros das seções,
inclusive já vinculados, para permitir regenerar as mesmas relações depois da
incorporação. `newly_linkable_items` depende do estado atual do catálogo; as
relações e seu digest lógico não dependem desse contador.

```bash
python scripts/consolidate_index_search.py merge-relations \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --overlay data/index_catalog/scoped_body_links_nova_execucao/relations.sqlite
python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

A segunda etapa modifica exclusivamente o catálogo experimental indicado.
Acrescenta relações com proveniência, sem promover registros ao banco canônico.
Na incorporação desta campanha, o digest de todos os pares anteriores foi
preservado; os 4.295 IDs beneficiados não possuíam candidatos anteriormente.
`integration.json` registra antes/depois, existência dos arquivos, repetição
idêntica do JSONL e `quick_check` do SQLite.

Este localizador depende dos registros com seus spans e IDs no catálogo de
entrada. Não substitui a receita de reconstrução da extração regional e não
torna, sozinho, o catálogo inteiro regenerável apenas a partir do OCR.

Validação: 17 testes focados (localizador novo, sequências e consolidação),
incluindo repetição determinística, página mista, fonte readonly, ambiguidade,
notação não suportada, spans alterados e mudanças de OCR fora da âncora.
