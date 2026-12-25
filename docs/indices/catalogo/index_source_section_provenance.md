# Identificação regional da origem dos verbetes

Implementação: `tools/indexing/regional_section_provenance.py`, executada por
`scripts/connect_index_source_sections.py`. Não usa inferência. Acrescenta
relações de proveniência ao catálogo experimental; não modifica OCR, verbetes,
referências impressas nem destinos físicos.

## O que identifica

Cada seção conserva separadamente:

- `title_raw`: título literal, arquivo de origem e intervalo de caracteres;
- `index_type`: organização editorial (onomástico, temático, incipits, misto,
  catálogo, capitula etc.);
- `indexed_material`: material mencionado no título (homilias, sermões,
  epístolas, santos ou mártires), quando reconhecido;
- evidências de região, cabeçalho, continuidade, versão da fonte e alternativas.

Esses campos descrevem a origem do verbete. Um índice de homilias não significa
que cada entrada seja uma homilia: pode ser um índice temático das homilias.
`INDEX` isolado conserva uma identificação genérica pesquisável.

## Algoritmo reproduzível

1. Selecionar as páginas de origem do catálogo, duas vizinhas de cada lado e
   as páginas das regiões históricas que intersectam essas origens. O inventário
   antigo serve somente para seleção; seus spans não estabelecem associações.
2. Reler o OCR atual e reconstruir sinais locais e regiões com o detector
   editorial v2. Continuidade exige páginas contíguas e evidência positiva.
3. Reconhecer títulos multilinha dentro do mesmo bloco XML, preservando offsets
   e texto literal. Aplicar gramáticas de títulos, não palavras dos verbetes.
4. Associar referências cujos spans atuais intersectam a região. Se o OCR mudou,
   tentar relocalizar a referência literal única na página, com limites que
   impedem confundir `123` com parte de `1123`. O hash registra a versão; sua
   mudança não bloqueia a associação.
5. Sem span seguro, conservar as regiões da página como alternativas. Cabeçalho
   corrente é evidência mais fraca e local: não se propaga indefinidamente.
   `ORDO RERUM` corrente não substitui automaticamente o índice anterior numa
   página mista. Falta de evidência recebe motivo explícito.
6. Para um item sem tipo específico, admitir uma ponte de uma página quando
   os cabeçalhos correntes dos arquivos imediatamente anterior e posterior
   possuem o mesmo título normalizado e tipo específico. Exigir estrutura de
   lista no corpo atual, span literal da referência e ausência de título interno
   novo, encerramento, prefácio ou cabeçalho de tipo conflitante. A ponte fica
   marcada como `bracketed_running_headers_candidate`, com ambas as fontes.
   Não há cadeia de herança: a página recuperada nunca serve de nova âncora.

`TABLE DES MOTS/EXPRESSIONS` passa a ser reconhecido como índice lexical;
marcadores antigos `[span]`, `[p]`, `[b]`, `[i]`, `[strong]` e `[em]` são ignorados
somente na representação usada para reconhecimento. O texto literal e seus
offsets permanecem intactos; outros colchetes e números não são removidos.

A comparação é por intervalos de caracteres, não por bbox. Nenhuma etapa
declara certificação visual. As prioridades da view são ordenação de evidências,
não probabilidades calibradas.

## Contraexemplos que orientam as regras

- PL065, físico 496: `INDEX OPERUM S. FULGENTII.` introduz entradas de assuntos;
  a palavra *operum* não basta para classificar como catálogo de obras.
- PL076, físico 754: `INDEX IN LIBROS MORALIUM ET HOMILIAS S. GREGORII.` identifica
  as obras indexadas, sem demonstrar a organização dos verbetes.
- PL060, físico 553: `INDEX RERUM ET NOMINUM...` mantém tipo misto de assuntos e
  nomes, em vez de escolher apenas onomástico.
- PL221, físico 575: o título reúne autores, obras, pessoas e assuntos;
  classifica-se como misto.
- PL143, físico 802: `INDEX ONOMASTICUS PERSONARUM ET LOCORUM...` fornece título
  e tipo explícitos.

As conferências desta rodada foram no OCR atual. Os arquivos exatos, spans e
exemplos de ocorrências estão em `sections.csv` e `samples.jsonl` da execução.
Os testes de mártires incluem fixtures sintéticas; não demonstram a presença
desse título específico na seleção real.

## Execução e reconstrução

A seleção compacta preservada permite repetir a campanha sem guardar o antigo
inventário regional de 178 MB ou os bancos intermediários desta execução:

```bash
python scripts/connect_index_source_sections.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --selection docs/fixtures/index_rebuild/index_source_section_selection.json \
  --workers 20 --out data/index_catalog/source_sections_rebuild

python scripts/connect_index_source_sections.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --apply-staged data/index_catalog/source_sections_rebuild/sections.sqlite
```

O diretório de saída deve ser novo. Para ampliar a população, omitir `--selection`
seleciona as origens atuais e vizinhas; `--region-inventory CAMINHO/sections.jsonl`
adiciona regiões intersectantes, se disponível. Novas origens fora da seleção
congelada recebem `outside_frozen_selection`.

A reconstrução depende do catálogo de ocorrências e do OCR, não só da seleção.
Isso recompõe esta camada de identificação, não todas as camadas históricas do
catálogo. OCR alterado pode produzir resultados diferentes intencionalmente.
São registrados hashes do código, detector, seleção, fontes e conteúdo lógico.
O teste serial/paralelo verifica igualdade lógica, não igualdade binária SQLite.

## Dados para consulta

`editorial_sections` e `item_editorial_sections` preservam todas as origens.
`item_editorial_section_evidence` conserva os spans e motivos de cada vínculo;
`regional_section_outcomes` registra o resultado por item. A view
`index_source_section_candidates` permite consultar títulos e tipos com
`evidence_priority`: abertura especializada 100, região por span 80, cabeçalho
local 40, dois cabeçalhos vizinhos concordantes 30, região de página com span
incerto 20. Prioridades empatadas ou origens
discordantes devem permanecer alternativas.

```sql
SELECT title_raw, index_type, indexed_material, source,
       assignment_kind, evidence_priority
FROM index_source_section_candidates
WHERE item_id = :item_id
ORDER BY evidence_priority DESC, section_id, origin;
```

A aplicação é transacional e idempotente. Reexecuções em novos diretórios
reutilizam vínculos com seção, classificação e evidência idênticas já existentes;
apenas associações/evidências diferentes são acrescentadas. Os motivos por item
e metadados da execução conservam a nova proveniência. Não somar os vínculos
como novos verbetes. Mudança da identidade fonte/referência entre preparação e
aplicação exige reconstruir a associação correspondente.

## Campanha de 2026-11-07

Saída: `data/index_catalog/source_sections_20261107_004/`.

| Medida da nova camada | Quantidade |
| --- | ---: |
| Páginas OCR lidas | 4.944 |
| Itens examinados | 379.802 |
| Itens com seção/título candidato | 370.961 |
| Itens com tipo específico candidato | 249.432 |
| Itens sem evidência regional | 8.841 |
| Itens com múltiplas alternativas nesta camada | 2.018 |
| Seções/cabeçalhos vinculados | 896 |
| Volumes com associações | 254 |
| Vínculos por span regional | 296.501 |
| Vínculos por cabeçalho local | 68.972 |
| Vínculos por região da página com span incerto | 7.506 |

Os vínculos podem ser múltiplos; os 896 identificadores incluem cabeçalhos
locais, não representam 896 índices históricos distintos. A cobertura diz
respeito aos itens existentes no catálogo, não à completude dos 407 volumes.
Título disponível e tipo específico são medidas diferentes.

Conservação: zero relações órfãs e todos os títulos vinculados coincidem com
seus spans no OCR atual. 69 testes focados passaram, cobrindo páginas mistas,
títulos ambíguos, alteração de OCR, alternativas, paralelismo e aplicação.
SHA lógico: `5a49a536e178c1c3871f089ed6b22b7ec232ee1a803fba49b122f7a8f7260585`.

A auditoria posterior à integração está em `section_provenance_audit.json`;
`integration.json` comprova conservação das contagens de itens e destinos.
Não confundir essas verificações mecânicas com precisão medida em fac-símiles.

Combinando esta camada com a proveniência anterior, o catálogo fica com
**372.515 itens com título de seção candidato**, **254.117 com tipo específico**,
**7.287 sem título associado** e **125.685 sem tipo específico**. Esses últimos
grupos se sobrepõem: possuir título genérico não implica conhecer o tipo.
Os 8.758 vínculos das aberturas especializadas anteriores foram preservados.
A reaplicação da mesma origem manteve 372.979 vínculos regionais sem duplicação.
Permanecem **344.736 itens com destinos candidatos**, **35.066 pendentes** e
**888.636 pares item/arquivo**. A identificação da origem não resolve destinos.

## Ampliação: cabeçalhos alternados, francês e markup

Campanha seguinte: `data/index_catalog/source_sections_20261107_005/`, mantendo
os mesmos 379.802 itens e 4.944 arquivos de entrada, com 20 processos.
O comparativo contra `_004` registra **3.385 novos itens com seção candidata**
e **14.137 novos itens com tipo específico**, sem perda de cobertura de seção
ou tipo nesta população. Não são 17.522 itens distintos: os grupos se sobrepõem.

Principais ganhos de tipo: PL058 (3.218), PL063 (2.284), PG033 (1.824),
PG157 (1.158), PG155 (1.129), PL010 (944) e PL183 (771).
Novos títulos/seções incluem PG157 (1.158), PL183 (771), PG030 (560),
PO010 (486), PO022 (252) e PG033 (158).

Exemplos conferidos no OCR atual: PG157/754 entre dois cabeçalhos
`INDEX ANALYTICUS`; PL063/712 entre dois `INDEX VOCABULORUM`; PL183/657
entre dois `INDEX RERUM ET VERBORUM`; PO022/315 com
`TABLE DES MOTS SYRIAQUES ÉTRANGERS OU REMARQUABLES`; PG033/855 com
`[span]INDEX IN CYRILLUM.[/span]`. Não houve conferência de fac-símiles nesta
rodada. As ligações inferidas entre páginas continuam explicitamente candidatas.

A integração acrescentou **14.137 vínculos diferentes**, reutilizando 371.313
vínculos idênticos da execução anterior. Não criou novas entradas nem destinos.
80 testes focados passaram, incluindo concordância bilateral, bloqueio por
prefácio/tipo incompatível, ausência de vizinho, prosa sem lista, reaplicação
entre diretórios e distinção entre ganho de tipo e de associação.

O reconhecimento local tem fingerprint próprio (`region_local_fingerprint`),
além do reconstrutor de regiões. Na campanha `_005` ele está no arquivo
`recognition_fingerprint.json`, registrado após a execução com o código de
reconhecimento inalterado; nas próximas execuções também estará no resumo.
SHA lógico da `_005`:
`f79c875944cc082996cb6b7812eb3a63aa043b38ffb41d12373ac5b6d50ca42d`.

Para obter o mesmo tipo de comparação em uma nova execução, acrescentar ao
comando de reconstrução:

```bash
--baseline data/index_catalog/source_sections_20261107_004/sections.sqlite
```

`comparison.json` apresenta os ganhos/perdas por volume; `comparison.csv`
enumera os itens afetados, fontes e tipos antes/depois. O baseline é opcional
para reconstruir; serve somente para medir diferenças. As contagens desta
seção medem cobertura de candidatos, não precisão ou recall editorial.

Após a integração, combinadas todas as origens: **375.900 itens com título/seção
candidato**, **268.254 com tipo específico**, **3.902 sem título** e **111.548
sem tipo específico**. A reaplicação acrescentou zero vínculos. A quantidade de
itens com destinos permanece 344.736, com 35.066 pendentes.
