# PG114: índices de autores, santos e assuntos da Diatriba

Implementação: `tools/indexing/pg114_index_grammar.py`; seleção regenerável:
`docs/fixtures/index_rebuild/pg114_index_sections.json`.

## Fontes e fronteiras

Foram lidos os seis OCRs físicos 79–84 em `teste/PG114/text/` e conferidos os
fac-símiles `teste/PG114/images/PG114-079.png`, `PG114-082.png`, `PG114-083.png`
e `PG114-084.png`. A leitura visual é amostral e feita pelo assistente; não
constitui certificação humana de todos os verbetes.

| Seção | Intervalo físico | Abertura / encerramento |
|---|---|---|
| Autores gregos | 79–81 | `CERTI AUCTORES GRÆCI,`; termina antes do título dos santos em 82 |
| Vidas e elogios de santos | 82–83 | `VITÆ SANCTORUM SEU ENCOMIA`; termina antes de `RERUM PRÆCIPUARUM` na própria 83 |
| Assuntos da Diatriba | 83–84 | `RERUM PRÆCIPUARUM`; termina antes de `DE AUCTORITATE ET TESTIMONIO METAPHRASTÆ.` na própria 84 |

A página 79 começa com uma carta que não pertence ao índice. A página 84
termina com um tratado francês igualmente excluído. O cabeçalho corrente de
84 já anuncia o tratado seguinte, mas o índice ainda ocupa a maior parte da
página: por isso o encerramento usa o título interno exato, não o cabeçalho.

O aviso da abertura 79 diz literalmente:

> Numeri ad eos te revocant quos in textu inter uncos posuimus.

Fonte OCR: `teste/PG114/text/a299e027-72ba-48f4-a6be-9b346db10378-079.txt`.
Esses números remetem à numeração entre colchetes no texto, **não às colunas
PG impressas no cabeçalho**. Como conferência textual de destino, a página
física 53 contém `[98] Καλὰς ...` e `[99] Λαμπρὰ ...`, inseridos numa lista
de incipits gregos e atribuições latinas. Isso sustenta o namespace próprio,
sem determinar automaticamente o destino de cada referência nesta etapa.

Na seção dos santos, listas como `Andreæ apostoli, 90, 43, 94, 17, 97, 5, 109, 4`
combinam localizadores principais e secundários. A tipografia que distingue
os papéis não está codificada no OCR. O parser preserva o grupo literal como
`bracketed_text_number_with_secondary_locator`; não transforma todos os
inteiros numa lista de páginas. A interpretação exata dos secundários e as
listas excepcionais ficam pendentes para um localizador específico.

## Gramática determinística

`parse_region_page(raw, *, source, volume, physical, scopes, section_context)`
recebe intervalos do OCR original e devolve `entries`, `residuals`, `context`.
Não há seleção de regra pelo ID do volume: a família declarada pela seção
seleciona autores, santos ou assuntos.

- Localiza grupos numéricos finais, listas com vírgula/ponto e vírgula/`et`,
  `ibid.`/`ib.` e sufixos `et seq.`/`etc.`.
- Separa cláusulas sucessivas no mesmo parágrafo e conserva o dono literal de
  cada grupo, com `entry_span`, `owner_span` e `reference_span` verificáveis.
- Mantém evidência de provável herança de sujeito em cláusulas `In`, `De`,
  `Ejus` etc.; a evidência nunca substitui silenciosamente o dono literal.
- Mantém `ibid.` literal e registra a referência anterior como evidência,
  inclusive entre páginas. Isso é uma relação editorial candidata, não um
  destino físico certificado.
- Não trata ordinais como `Dominica 3. Jejuniorum` como referências finais.
- Preserva remissões `Vide ...`, parágrafos sem referência e continuações
  numéricas órfãs como resíduos. Letras alfabéticas e títulos ficam separados.
- A fonte não é corrigida: por exemplo, o `180` de Michael Psellus em 81 fica
  literal; uma possível falha de OCR não autoriza convertê-lo em `100`.

Uma unidade extraída é uma **cláusula com grupo de referências**. Não é
necessariamente um verbete tipográfico completo: um autor pode render várias
cláusulas. As entradas não referenciadas continuam preservadas em resíduos.

## Resultado inicial e limites

Execução de 7 de novembro de 2026, OCR disponível nessa data:

| Seção | Cláusulas com referências |
|---|---:|
| Autores | 392 |
| Santos | 190 |
| Assuntos | 91 |
| Total | 673 |

Seis arquivos, três seções, sete pares página/seção; zero propostas com spans
inválidos. Sete testes passam, incluindo replay determinístico das seis páginas,
fronteiras mistas, ibid., ordinais e números secundários. Contagem e validade
literal não demonstram recall ou correção editorial integral.

Pendências explícitas:

- Continuação de `De Christi` entre 79–80, de `In mulieres unguenta feren-`
  entre 80–81 e da Natividade/Apresentação de Maria entre 82–83. Os fragmentos
  ficam preservados; não se fabrica um span contínuo atravessando arquivos.
- Listas adjacentes sem novo dono, como `58, et seq. 49, 136, et seq.` em 84,
  ainda deixam grupos numéricos órfãos nos resíduos.
- Hierarquia de sublemas não explicitamente repetidos (Cristo, Maria, Cruz)
  não é inferida só por semelhança temática.
- A primeira versão conserva número e contexto; não localiza destinos nem
  altera banco canônico.

## Reprodução

```bash
.venv/bin/python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pg114_index_sections.json \
  --workers 1 --out data/index_catalog/pg114_reviewed_rebuild

.venv/bin/python -m pytest tests/test_pg114_index_grammar.py -q
```

O ensaio deste agente foi gravado apenas em `/tmp/pg114_grammar_agent_20261107`.
As fontes e fronteiras são reconstruídas do OCR corrente pelas citações do
manifesto. Hashes registram proveniência, sem bloquear releituras de OCR corrigido.
