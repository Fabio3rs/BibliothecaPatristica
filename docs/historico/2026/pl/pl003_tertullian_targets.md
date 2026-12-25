# PL003: índice deslocado de Tertuliano

O índice dos físicos **807–849 de PL003** não remete principalmente ao corpo
de PL003. A abertura diz `INDEX GENERALIS. IN OPERA TERTULLIANI.`; o *Monitum*
explica que deveria ter aparecido `at secundi nempe tomi calcem`, mas foi
adiado por falta de espaço e tempo. A nota abaixo distingue **tomo romano,
coluna arábica e subdivisão por letra**.

Fontes atuais verificadas:

- PL003/807: `teste/PL003/text/18af8a0f-5a90-4c9e-b2bd-8cf36fc44e37-807.txt`.
  Nota: `Prior nota arithmetica, charactere Romano descripta, indicat tomum;
  posterior, charactere Arabico, columnam; littera, columnæ partem quæ eidem
  litteræ subjacet.`
- PL001/8: título TERTULLIANI, PARS PRIMA, TOMUS PRIMUS.
- PL002/7: título TERTULLIANI, PARS SECUNDA, TOMUS SECUNDUS.
- PL003/849: limite antes do título interno `SYLLABUS RERUM`, seguido de
  `QUÆ IN HOC VOLUMINE INCLUDUNTUR.`. O cabeçalho corrente já antecipa o
  catálogo enquanto ainda há verbetes de V–Z; não serve como corte.

Essas evidências vinculam **I → PL001; II → PL002**. O script valida os
literais atuais e registra seus spans. Não transforma qualquer romano em
volume do corpus: `III, 517 B`, presente neste OCR, continua pendente.
No fac-símile PL003/807 a referência de Aaron parece `II, 517 B`; esta
rodada não altera a fonte nem substitui automaticamente III por II.

## Algoritmo

`tools/indexing/pl003_tertullian_targets.py` usa a gramática existente
`tome_candidates` para grupos explícitos e herança dentro da mesma lista.
Converte a coluna em par ímpar/par somente nos dois volumes comprovados.
Cabeçalhos vizinhos sustentam sequências; lacunas curtas podem gerar candidatos
entre âncoras concordantes. Cabeçalhos isolados permanecem alternativas com
score menor. Não se aplica um deslocamento único a todo o volume.

Os registros legados não têm spans de proprietário. O adaptador verifica o
span literal da referência e marca `reference_span_current_owner_unverified`.
Isso permite oferecer uma página candidata sem inventar evidência do lema.
Referência alterada não é realinhada apenas porque o mesmo número aparece
em outro lugar. O hash antigo não bloqueia alterações fora desse span.

O diagnóstico contabiliza cada coluna de ranges até 40, números residuais,
`ibid.` não interpretado e extensões abertas. Um prefixo localizado não torna
a lista completa. Letras A–D são preservadas, sem certificação de passagem.

## Conferência pontual

Foram abertos os fac-símiles `teste/PL003/images/PL003-807.png` e
`teste/PL001/images/PL001-215.png`. O verbete **Digitorum gesticuli
supputatorii — I, 387 A** recebe PL001/215; o texto impresso contém
`cum digitorum supputariis gesticulis` na coluna 387. O arquivo OCR é
`teste/PL001/text/7d69da2f-ae6f-4102-a13e-498df6ca0405-215.txt`.
É uma conferência pontual, não medição independente de precisão global.

Dos 1.746 registros sem destino selecionados, **1.489** ganharam candidatos
em 1.778 ligações. Restaram 257; 48 resultados têm localizadores parcialmente
cobertos. Os 58 registros anteriormente vinculados não foram modificados.
Receita e integração: [prioridades de localização](../recuperacao/priority_index_recovery.md).
