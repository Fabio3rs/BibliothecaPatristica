# Gramáticas dos índices ausentes: PO002, PO007, PO011 e PO013

Rodada mecânica de 2026-11-07. A seleção reproduzível está em
`docs/fixtures/index_rebuild/po_missing_index_sections.json`; a implementação é
`tools/indexing/missing_po_region_parser.py`, versão `missing-po-regions-v3`.
Nenhuma fonte OCR nem banco canônico foi alterado. Os registros são candidatos
literais pesquisáveis, não transcrições certificadas ou destinos resolvidos.

## Seções efetivamente relidas

| Volume | Seção / páginas físicas | Registros candidatos |
| --- | --- | ---: |
| PO002 | Mártires persas, nomes gregos/siríacos, 568–570 | 149 |
| PO007 | Mártires, nomes siríacos, 98–99 | 19 |
| PO007 | Citações bíblicas, 100 | 84 |
| PO011 | São Lucas estilita, índice grego, 294–296 | 191 |
| PO011 | São Lucas estilita, índice francês, 297–300 | 272 |
| PO011 | Vida de Isaac, nomes, 396–397 antes de CITATIONS BIBLIQUES | 72 |
| PO011 | Vida de Isaac, citações bíblicas, 397 depois desse título | 42 |
| PO011 | Ammonas, citações bíblicas, 496 | 72 |
| PO011 | Ammonas, nomes e matérias, 497–500 | 321 |
| PO011 | Ammonas/Ammonii, palavras siríacas e equivalentes gregos, 501–510 | 1.014 |
| PO013 | Sargis, nomes franceses, 106–107 | 133 |
| PO013 | Sargis, nomes etíopes, 108 | 46 |
| PO013 | Sargis, palavras, 109 | 22 |
| PO013 | Sargis, citações bíblicas, 110–115 | 328 |
| PO013 | Documentos da Igreja nestoriana, citações, 333–334 | 136 |
| PO013 | Mesma coletânea, nomes siríacos, 335–338 | 379 |
| **Total** | **16 seções, 46 arquivos** | **3.280** |

Totais por volume: PO002 149; PO007 103; PO011 1.984; PO013 1.044.
São 2.393 grupos `page_line`, 689 `page`, 178 `bracketed_page` e 20 remissões
nominais `cross_reference`. Grupos podem conter várias ocorrências numéricas;
esses números não medem pessoas distintas nem referências individualmente validadas.

## Origem das regras

O manifesto conserva citações literais e páginas físicas. O runner relocaliza
cada citação no OCR atual, guarda seu caminho e span, e exige ocorrência única;
hashes são proveniência, não uma trava para OCR corrigido.

- **PO002/413**, rosto de *Actes des martyrs persans*; **568**, abertura do índice:
  `A = Assémani; Bº = Bedjan; S = Synaxarium`. A parte após o travessão editorial
  pode citar essas edições. Ela continua integralmente em `reference_raw` e
  `external_gloss`, mas não fornece números locais a `page_line_tokens`.
  Datas parentéticas como `(† 344)` pertencem ao proprietário, não à referência.
- **PO007/13**, tratados sobre mártires, Sexta-feira de Ouro e Rogações;
  **98** abre nomes próprios, **100** abre a tabela bíblica, **101** já é sumário.
  Em 98 o OCR preserva nomes siríacos e omite os números. Isso produz resíduos,
  sem inventar referências nem utilizar a numeração da linha seguinte.
- **PO011/151**, *Vie de saint Luc*, e **294/297**, notas dos dois índices:
  páginas da introdução ou páginas, linhas e notas do texto grego/tradução.
  Um lema grego minúsculo é início de entrada; não é continuação latina.
- **PO011/307**, rosto da *Vie d'Isaac*; **397**, transição dentro da página entre
  nomes/varia e citações. O segundo parser reconhece `Ps., v, 7 [51]` e a série
  de cláusulas seguintes, preservando um span por citação e herdando o livro.
  Trechos malformados, inclusive `[page 11.` sem fecho, ficam residuais.
- **PO011/399**, rosto de *Ammonas, successeur de saint Antoine*;
  **501**, aviso: palavras siríacas do fascículo atual 410–432, palavras de
  *Ammonii epistolae*, tomo X fascículo 6, [15]–[65], e equivalentes gregos
  presentes em 403–487. Cada token reconhecido recebe candidato de volume
  PO010 ou PO011 conforme essas faixas; fora delas fica sem volume atribuído.
  São sugestões apoiadas no aviso, não links físicos já resolvidos.
- **PO013/13** diz *Sargis d'Aberga (Fin)*. **15** remete explicitamente à
  primeira assembleia etíope em tomo III, fascículo 4, e ao grego em tomo VIII,
  fascículo 5. O índice pode abranger material anterior: `work_scope` conserva
  `cross_fascicle_possible`, sem mapear todos os números baixos para PO013.
- **PO013/106,108,109,110** distinguem páginas, páginas/linhas e o último número
  da linha como destino. **123** apresenta uma coletânea: Crisóstomo, textos
  monofisitas, Timóteo, Filoxeno, Bar Hebraeus, Nestório. Os índices 333–338 não
  pertencem exclusivamente a Filoxeno. **333** manda usar a paginação entre
  colchetes; o namespace é conservado mesmo quando o número impresso na tabela
  não tem colchetes.

Fac-símiles conferidos nesta rodada: `teste/PO011/images/PO011-501.png` e
`teste/PO013/images/PO013-110.png`. Confirmam os avisos, subdivisões tipográficas
e a organização em colunas. Isso não é revisão visual integral das 46 páginas.

## Algoritmos e limites

1. Recortar apenas os corpos XML dentro da seção delimitada, mantendo offsets
   do XML original. Fechar a seção antes do próximo título em páginas mistas.
2. Identificar rubricas bíblicas, inclusive com ponto final e abreviaturas.
   Separar expressão bíblica do destino por líderes pontilhados. Nas famílias
   declaradas, capítulos romanos e linhas árabes subsequentes permitem herança
   de versículo; travessão + romano repete livro, travessão + árabe repete capítulo.
3. Reconhecer pares página/linha por subscritos, underscore ou vírgula declarada;
   nunca transformar `34₁₂` em página 3412. Conservar notas e campos pendentes.
4. Juntar linhas numéricas e descrições continuadas dentro do bloco. Não juntar
   automaticamente lemas gregos minúsculos. Capitalização latina pode continuar
   um proprietário ainda sem referência (por exemplo “Théodore et Pacôme”).
5. Nas famílias de nomes, reticências dentro do lema não são líderes de referência.
6. Mais de um líder na mesma linha indica possível intercalação de colunas. A
   linha permanece residual e o contexto bíblico é reiniciado, evitando herança
   de um livro incorreto. O caso mais importante é **PO013/112**.
7. Conservar cláusulas compostas, equivalentes gregos/siríacos e descrições
   extensas com flags. Atribuição individual de cada número ainda exige uma
   segunda segmentação; não se deve tratar um grupo como uma referência única.

Pendências explícitas nesta leitura: 313 proprietários com marcador de OCR
`[ilegivel]` ou equivalente (inclui parciais), 60 entradas bíblicas sem livro
recuperável depois de intercalação, uma expressão bíblica não analisada,
2 sem capítulo e 448 grupos com possível cláusula/lemma paralelo. Existem
continuações entre blocos/páginas ainda não reconstruídas; os fragmentos e
resíduos permitem retomá-las sem alterar a fonte.

Auditoria independente dos spans: **124.680 caracteres de corpo**, **99.838
consumidos por candidatos**, **24.842 residuais**, **486 ocorrências numéricas
residuais**, **zero sobreposições**; 3.080 caracteres estruturais separados.
Resíduo inclui títulos legítimos. Esses percentuais não medem recall do impresso.
Nenhuma regra assume que todo conteúdo do fac-símile está no OCR atual.

## Reprodução

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/po_missing_index_sections.json \
  --workers 4 \
  --out data/index_catalog/po_missing_grammars_rebuild

python -m pytest tests/test_missing_po_region_parser.py -q
```

A saída deve ser nova. O catálogo consolidado é opcional, via `--catalog`, apenas
como identidade de origem para posterior incorporação experimental. O runner
produz staging SQLite, resíduos, inventário e auditoria de conservação. Na leitura
local final houve zero propostas inválidas e 34 testes passaram. Não houve
inferência paga, busca vetorial ou gravação canônica.

A revisão da amostra conjunta acrescentou a regra de datas em prosa: `11 août
488` não é uma página. Se houver `p. 27 et 28`, apenas esses números compõem a
referência; sem localizador explícito, o namespace é `editorial_locator_unparsed`.
Depois de `AUTRES CITATIONS`, citações patrísticas/conciliares recebem
`citation_kind=non_scripture_citation`; continuam pesquisáveis na seção de origem.
