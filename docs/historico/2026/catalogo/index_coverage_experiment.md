# Cobertura e descoberta mecânica de índices

Implementado em 2026-11-05 para ampliar o levantamento além dos arquivos já
cadastrados no banco de índices. O scanner não resolve destinos, não certifica
seções e não chama APIs. Todo resultado fica no banco experimental e em artefatos
separados; o banco atual é aberto com `mode=ro` e `PRAGMA query_only=ON`.

## Motivo e alcance

O levantamento anterior de 1.101 arquivos/87 volumes selecionava origens e
intervalos do cadastro. Isso deixava de fora índices ainda não cadastrados.
A nova CLI `scripts/survey_index_coverage.py` combina:

1. As últimas N posições físicas disponíveis de cada diretório de volume/parte.
2. Intervalos físicos das seções cadastradas, inclusive fronteiras gerais.
3. Origens individuais das entradas, mesmo fora dos intervalos.

N padrão = 24, máximo = 100. Não é leitura integral do corpus. Partes como
PG086.01 são mantidas separadas. O sufixo identifica o arquivo físico, nunca
o número editorial citado. Arquivos ambíguos e limites inutilizáveis são
registrados; não há substituição silenciosa por outro basename.

O detector procura títulos curtos e linhas com INDEX/INDICES, ONOMASTIC*,
LEXICON/GLOSSARIUM e certas formas francesas, além de fronteiras ORDO RERUM,
ERRATA/CORRIGENDA e TABLE DES MATIÈRES. Reutiliza o scanner de notas editoriais
existente. Conserva trecho literal, span e hash de cada fonte. São pistas
lexicais: títulos gregos/orientais, OCR corrompido, páginas sem título e índices
mais anteriores podem escapar. Menções em prosa e índices gerais podem produzir
falsos positivos. `ownership=uncertain` em todos os sinais.

## Execução real

```bash
python scripts/survey_index_coverage.py \
  --all-volumes --tail-pages 24 --workers 20 \
  --out data/index_entry_parser/coverage_all_tail24_next
```

Resultado preservado: `data/index_entry_parser/coverage_all_tail24_001/`,
run `7413c108acba4fd9a637e1df5892d9a6`.

| Medida | Resultado |
|---|---:|
| Diretórios de volume/parte | 407 |
| Arquivos selecionados e lidos | 10.513 |
| Erros de leitura | 0 |
| Volumes com seção própria cadastrada a auditar | 46 |
| Volumes sem seção própria cadastrada, com pistas de índice | 248 |
| Volumes sem índice confirmado no recorte | 113 |
| Páginas com pistas fora dos intervalos próprios cadastrados | 2.205 |
| Volumes dessas 2.205 páginas | 274 |

Os 248 não são 248 índices certificados; os 113 não são volumes sem índices.
As 2.205 páginas incluem também 26 volumes que já tinham alguma seção própria.
Uma pendência de inventário: `PG066:alpha:addressee:001` tem limites físicos
inutilizáveis. As origens individuais continuam sendo consideradas.

## Reaproveitamento do localizador

O inventário importa as regras de elegibilidade, leitura do número inicial e
bloqueios editoriais de `scripts/resolve_alphabetical_unresolved.py`. Não roda
o localizador contra todo o corpus nesta etapa. A fila de referências é um
planejamento baseado no estado atual do cadastro, sem novas associações:

| Rota de trabalho | Referências |
|---|---:|
| Entrada numérica compatível; confirmar namespace antes do localizador | 20.133 |
| Bloqueio editorial de namespace | 5.426 |
| Origem não única | 5.425 |
| Segmentação agrupada | 1.233 |
| Página/linha exige mapa de seção | 971 |
| Tomo/edição/série explícita exige mapa | 629 |
| Intervalo exige extensão completa | 345 |
| Componente de linha, não página | 53 |
| Notação ainda não interpretada | 50 |
| Localizador interno de obra | 2 |
| Resolução existente, não revalidada | 1.042 |
| Fora do escopo de referências materiais | 5.526 |

As primeiras dez linhas somam 34.267 pendências. A compatibilidade numérica das
20.133 não certifica a paginação, a segmentação ou a atribuição ao lema. O
localizador atual trata intervalos pelo início; por isso eles foram separados,
evitando apresentar uma localização do começo como cobertura integral.

## Passagem ao parser existente

`scripts/survey_index_entry_parser.py` agora aceita `--discovery-manifest`.
O manifesto seleciona somente as fontes indicadas, com filtro opcional
`--volume`. Valida caminho/volume/página, hashes e spans antes de processar,
e revalida o hash ao despachar cada tarefa. Fontes duplicadas ou evidências
incompatíveis são rejeitadas. Reaproveita o parser PO, o parser genérico,
comparações existentes, fingerprints, retomada, amostragem e SQLite WAL.

```bash
python scripts/survey_index_entry_parser.py \
  --discovery-manifest data/index_entry_parser/coverage_all_tail24_001/discovery_candidates.jsonl \
  --workers 20 --seed 42 --sample-per-stratum 1 \
  --out data/index_entry_parser/discovered_indices_parser_next
```

Executado em `data/index_entry_parser/discovered_indices_parser_001/`, run
`1dfc8043e93e40a1b773d32824d8364e`: 2.205 páginas, 1.740 com unidades candidatas,
465 sem candidatos e nenhum erro. Foram produzidas **214.498 unidades candidatas**,
12.971 resíduos e uma amostra estratificada de 875 itens. Todas as unidades levam
`discovery_ownership_unverified`. Não são 214.498 verbetes aprovados ou referências
resolvidas. Muitos formatos ainda geram concatenações e interpretações inadequadas.
O conjunto não deve ser importado nem usado como ouro sem revisão.

## Conferência dirigida em bancos OCR somente leitura

Consultados `data/ocr_versions.db` e `data/tesseract.db` com `mode=ro` e
`query_only=ON`, conforme orientação do usuário. A busca selecionou quatro
páginas por volume/número e vinculou Tesseract pelo hash da imagem. Registro:
`coverage_all_tail24_001/ocr_version_review.json`.

| Página | Observação | Implicação |
|---|---|---|
| PL018/788 | `Objectum, § 174; § 218.` e subitens gramaticais em múltiplos OCRs; Tesseract confunde § com $ | Exige gramática de parágrafos/subitens; os inteiros não devem ser tratados como páginas |
| PL039/470 | `SERM. CCXLIX. De extremo judicio, 1.` seguido de resumos numerados | Título INDEX também pode designar conteúdo geral; validar seção antes da extração alfabética |
| PL145/599 | Qualificadores `t. III`, `Collect. V. T.` e texto corrompido | Precisamos tanto de gramática de tomo/obra quanto de revisão da leitura |
| PG112/739 | Theophylactus e `367` repetidos em diferentes versões | Bom caso para estudar referências simples, mas o destino e sua edição continuam não verificados |

Foram consultadas 14 versões OCR e três resultados de cache Tesseract. PL145 e
PG112 têm versões com hashes de imagem diferentes: não assumir que são a mesma
digitalização. Nenhuma versão foi promovida e nenhum texto foi substituído. Essa
conferência foi textual, dirigida pelo assistente; não houve avaliação visual nem
formação de gold independente.

## Artefatos, persistência e próximos passos

- `volumes.csv`, `volumes.json`, `report.md`: cobertura por diretório.
- `pages.jsonl`: fontes lidas, hashes, sinais, motivos da seleção e erros.
- `discovery_candidates.jsonl`: pistas fora das seções próprias cadastradas.
- `reference_worklist.jsonl`: referências existentes e sua rota mecânica.
- `sections.json`, `issues.json`, `config.json`, `summary.json`: snapshot e limites.
- SQLite experimental: `index_coverage_runs` e `index_coverage_volumes`; o parser
  continua usando suas tabelas existentes. O conjunto completo de evidências de
  descoberta fica nos artefatos JSONL; conservar o diretório junto ao experimento.

Ordem de trabalho recomendada: revisar títulos/limites dos novos candidatos,
agrupar formatos, ampliar parsers com regressões e só então declarar namespaces
e construir mapas de destino. Preservar desconhecidos e distinguir índices de
sermões, gramática, Bíblia e tabelas gerais. Expandir o recorte quando a seção
começar antes das últimas 24 páginas ou houver sinais fora desse alcance.
Qwen/Jev continuam posteriores à reconstrução do lema e à delimitação dos
candidatos numéricos, sem execução automática nesta etapa.

O experimento posterior de [identificação regional](../parser/editorial_regions_experiment.md)
acrescenta distinção entre títulos internos, cabeçalhos correntes, menções e
apontamentos de catálogo, com spans e namespaces candidatos por seção. Foi
validado contra os oito volumes da auditoria visual; não promove automaticamente
as pistas deste scanner nem reconstrói regiões omitidas pelo OCR.

Testes: **159 passaram** na suíte de cobertura, parsers, ponte de localização,
folhas de rosto e auditor de numeração. Incluem proteção do banco atual,
ausência não inferida, partes de volumes, spans literais, fontes ambíguas,
manifesto alterado, passagem ao parser e flags de ownership não confirmado.

## Aproveitamento de outros materiais estruturados

Por orientação do usuário, a descoberta também deve alimentar a extração de
materiais que pertencem à pipeline geral. Identificar um resumo de sermão em
vez de índice alfabético não é motivo para descartá-lo. A separação de tipos
evita confundir numeração de itens com páginas e permite reutilizar o conteúdo.

Primeiro perfil implementado: `sermon-summary-literal-v1`, em
`tools/indexing/sermon_summary_experiment.py`. Reconhece cabeçalhos SERM./SERMO
seguidos de numeral romano em páginas com cabeçalho INDEX. Mantém:

- número literal do sermão, sem corrigir a sequência romana;
- título e resumo quando existe separador explícito por travessão;
- itens numerados, texto e spans, com papel `summary_item_not_page`;
- referência numérica terminal candidata, com página/coluna ainda não decidida;
- texto integral, partes não atribuídas, possíveis continuações e hashes;
- `pipeline_hint=general`, sem afirmar ownership certificado ou destino resolvido.

Também reconhece vários cabeçalhos SERM. na mesma linha separados por travessão.
Essa variação apareceu em PL040/702; a primeira versão concatenava um catálogo
como se fosse um resumo. O caso foi corrigido e virou regressão. Sem separador
claro entre título/resumo, conserva o conteúdo em `unassigned` com tipo
`sermon_catalog_or_unseparated_summary`, em vez de inventar a divisão.

```bash
python scripts/extract_sermon_summaries_experiment.py \
  --source-manifest data/index_entry_parser/coverage_all_tail24_001/discovery_candidates.jsonl \
  --workers 20 \
  --out data/index_entry_parser/sermon_summaries_next
```

Resultado final desta rodada: `data/index_entry_parser/sermon_summaries_discovery_002/`,
run `6a3a66a4e57f4936a4fdd545eb24006b`. A execução `_001` conserva o diagnóstico
anterior à correção dos cabeçalhos na mesma linha; utilizar `_002` para análise.

| Medida | Quantidade |
|---|---:|
| Fontes do manifesto examinadas | 2.205 |
| Páginas com registros reconhecidos | 6 |
| Registros candidatos | 179 |
| Resumos com separador reconhecido | 79 |
| Catálogos ou título/resumo não separados | 100 |
| Itens numerados dos resumos | 307 |
| Registros com numeração irregular de itens | 4 |
| Registros sem localizador terminal / possível continuação | 5 |
| Erros de leitura ou hash | 0 |

Distribuição: PL013 3, PL039 82, PL040 59, PL046 35. Não é uma estimativa do
total de sermões ou de resumos no corpus. A gramática ainda é específica; os
resíduos e fontes não reconhecidas permanecem disponíveis para outros perfis.

Exemplo real PL039/470: `SERM. CCXLIX. De extremo judicio, 1.` conserva o `1.`
do título; extrai separadamente os seis itens iniciados por `1. Sacerdos ne
quærat...` até `6. Nec ulli procrastinanda...`, e o localizador terminal
`2205-2208`. Não converte os seis números de item em seis páginas. Tampouco
decide automaticamente se 2205–2208 são páginas ou colunas.

Artefatos: `materials.jsonl`, `pages.jsonl` (inclui resíduos), `config.json`,
`summary.json`. SQLite experimental: `structured_material_runs` e
`structured_material_candidates`. Todos os registros continuam `verified=false`
e `import_ready=false`. O parser não faz junção automática entre blocos ou
páginas; fragmentos incompletos aguardam reconstrução de continuidade.

A suíte ampliada tem **165 testes**, incluindo seis regressões do extrator de
sermões: título com número, itens versus páginas, sequências repetidas,
resumos sem itens, separador ausente, catálogo na mesma linha, resíduos,
mudança de hash e preservação do banco atual. Nenhuma inferência foi executada.
