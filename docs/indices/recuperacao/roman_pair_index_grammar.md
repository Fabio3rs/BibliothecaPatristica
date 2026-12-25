# Índices com pares romano/arábico: PL005

Implementação mecânica: `tools/indexing/roman_pair_index_grammar.py`.
Plano reexecutável: `docs/fixtures/index_rebuild/pl005_roman_pair_sections.json`.
O parser é selecionado por `parser: roman_pair`, não pelo ID do volume.

## Convenção e limites documentados

Em `teste/PL005/text/5b08503c-b647-4afb-be45-625268448386-652.txt`, a abertura
`INDEX PRIMUS / SCRIPTORUM QUI AB ARNOBIO CITANTUR` declara literalmente:

> NUMERUS MAJOR LIBRUM, MINOR CAPUT INDICAT.

O fac-símile `teste/PL005/images/PL005-652.png` foi examinado diretamente pelo
assistente em 2026-11-07. Confirma a regra: romano identifica o **livro**, arábico
o **capítulo**, da obra de Arnóbio em sete livros. Não são referências a páginas
nem a tomos da Patrologia. O contexto da família registra `book_chapter`, a obra e
o limite de sete livros; o aviso da abertura fica como evidência literal.

| Seção | Arquivos físicos | Registros de cláusulas/entradas |
| --- | --- | ---: |
| INDEX PRIMUS, SCRIPTORUM QUI AB ARNOBIO CITANTUR | 652–653, página mista | 69 |
| INDEX II, RERUM | 653–658 | 1.244 |
| INDEX III, VOCUM AC LOCUTIONUM PRÆCIPUARUM | 659–664, página mista | 1.415 |
| Total | 13 arquivos distintos; 14 pares seção/página | **2.728** |

A fronteira da terceira seção foi conferida em
`teste/PL005/images/PL005-664.png`. A página ainda contém três colunas de índice
até `Zelotypi pusiones VII, 21.`, apesar de o cabeçalho já dizer `PRÆFATIO`.
A extração termina no título de prefácio do corpo, reconhecido pela sequência
literal `\n    PRÆFATIO.\n`, que é única no OCR. Não corta no cabeçalho.

Também foi examinada `teste/PL005/images/PL005-659.png`: a borda esquerda da
própria imagem corta várias iniciais A, reproduzidas como `bjicere`, `bligurrire`
etc. O parser mantém essas leituras literais; não inventa as letras ausentes.
A inspeção visual foi dirigida a convenções e fronteiras, não uma amostra cega
de precisão nem uma transcrição humana integral.

## Gramática e proveniência

- `Combibere, coimbibere V, 30` mantém o romano fora de `owner_raw`.
- `Cicero (M. T.) III, 6, 17; IV, 38` produz uma cláusula com três localizadores:
  livro III capítulos 6 e 17, livro IV capítulo 38. A herança de III em 17
  conserva o span e o texto do antecedente.
- `Caput nocens VII, 38, sanctissimum IV, 34, rerum et columen I, 29` produz
  três cláusulas com referências próprias. A dependência temática é uma
  hipótese sinalizada com evidência do proprietário anterior, sem substituir o
  proprietário literal da cláusula.
- Quebras de linha dentro do par são aceitas. Hífens de translineação dos lemas
  são preservados no texto e sinalizados; não se reescreve o OCR.
- `ibid.` conserva a remissão e, quando disponível na mesma seção, o último
  par explícito interpretado e sua proveniência. Sem antecedente fica pendente.
- Uma linha nova em minúscula, por si só, não herda o lema da linha anterior.
- `seq.`, `seqq.`, `etc.`, `passim` e qualificadores semelhantes são conservados,
  sem expandir automaticamente capítulos que não estejam impressos.
- Sem contexto editorial fornecido, o namespace fica
  `roman_arabic_pair_unknown`; assinatura tipográfica não basta para nomeá-lo.

Cada cláusula tem `owner_span`, `reference_span`, `entry_span`, textos literais,
fonte, seção, hash de proveniência e flags. `locators` decompõe a lista em pares,
com spans individuais e evidência da herança. O parser não localiza páginas,
não lê modelos e não modifica banco nem fonte. O runner registra OCR atual e
recalcula os spans; um hash antigo não substitui a verificação literal.

## Resíduos e limites explícitos

O processamento completo das três seções produz **3.125 átomos localizadores**,
94 cláusulas com `ibid.` apoiado em antecedente e 136 grupos com romano herdado
em listas. Há zero propostas com spans inválidos e zero sobreposições entre
entradas. Todos os caracteres não brancos selecionados são contabilizados uma
vez entre entradas e resíduos nos testes.

A auditoria independente do runner mede 84.723 caracteres de corpo selecionado:
70.001 dentro de spans de entradas, 14.722 fora. Esse complemento inclui
indentação, pontuação, títulos e resíduos reais; **não corresponde a 17,4% de
verbetes perdidos**. Foram contadas 18 ocorrências numéricas residuais, incluindo
marcador sobrescrito e continuações ainda não estruturadas.

Pendências concretas preservadas:

- 653: continuação entre blocos `56, 52, 64, IV, 16`, após Platão. Não recebe um
  lema inventado no novo bloco.
- 656: início `III, 29`, sem proprietário no próprio bloco.
- 662: continuação `V, 20, V, 40; VI, 17, 19; VII, 5, 22, 28`.
- 654: `39.` depois de um qualificador; 655: `Tyrius 10.` sem romano; 657:
  `22 seq.`. Permanecem resíduos em vez de contaminar o lema seguinte.
- 661: `funesta busticeta, 1, 41.` traz dígito 1 onde a gramática exige romano;
  `pericula VIII, 40.` excede os sete livros declarados. Nenhuma correção
  I/1 ou VIII/VII é aplicada automaticamente. A causa exata demanda fonte
  alternativa/fac-símile; a gramática apenas identifica a incompatibilidade.

Os números são candidatos estruturados. Nem cobertura de OCR nem conformidade
sintática certificam que todas as associações impressas estejam corretas.
Continuações entre blocos/páginas devem ser reconciliadas com fragmentos e
proveniência; não concatenar intervalos contendo XML e outras entradas.

## Reprodução

```bash
python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pl005_roman_pair_sections.json \
  --workers 1 --out data/index_catalog/pl005_roman_pairs_rebuild

python -m pytest tests/test_roman_pair_index_grammar.py -q
```

Treze testes passam, incluindo todas as páginas das três seções, replay idêntico,
validação de spans, conservação de caracteres, pares repetidos, contexto de
`ibid.`, isolamento das cláusulas e testes negativos para números sem romano,
romanos inválidos, livros fora do escopo e XML. A contabilização foi obtida
pelo runner com o plano completo, não pela soma de exemplos escolhidos.
