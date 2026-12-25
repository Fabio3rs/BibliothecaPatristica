# Formatos do piloto: PG040, PG127 e PO022

Inspeção em 2026-11-05. Cinco arquivos OCR foram lidos e processados offline por
`tools.indexing.entry_parser_experiment.parse_page`, com o perfil
`generic-literal-experimental`. Não houve acesso a API, modificação de SQLite
nem revisão visual nova de fac-símiles. As conclusões abaixo são sobre o OCR
atual e os limites observados do parser; não constituem ground truth editorial.

## Resultado do teste

| Volume/arquivo físico | Formato observado | Unidades candidatas | Residuais | Fração sintática consumida |
| --- | --- | ---: | ---: | ---: |
| PG040/427 | Fim de índice nominal sem vírgula após lema, seguido por tabela de edições | 9 | 10 | 12,08% |
| PG127/750 | Índice analítico hierárquico; início de seção no meio da página | 123 | 3 | 84,60% |
| PG127/753 | Índice analítico com subentradas e `ibid.` | 185 | 3 | 98,30% |
| PO022/313 | Nomes siríacos, locators numéricos com subscritos e notas | 1 | 20 | 8,95% |
| PO022/318 | Palavras gregas, subscritos, notas e `cf.` | 3 | 3 | 45,31% |

Essas contagens são unidades sintáticas, **não número de lemas corretos**.
Os quatro agrupamentos de PO022 estão incorretos como unidades de verbete e
receberam flags. Alta cobertura em PG127/753 não valida a hierarquia nem a
interpretação de referências. Todas as unidades têm `unvalidated_profile`,
`candidate_only`; nenhum arquivo tem `import_ready=true`.

## PG040/427: dois formatos no mesmo arquivo

Fonte: `teste/PG040/text/ef8e8d4f-8c6d-4c3a-b2e2-aa66ad4ab313-427.txt`.

O início traz `Platonici 32, 50.` e `Pythagorei 91.`. O parser desenvolvido para
`lema, número.` exige vírgula antes da lista; por isso extrai apenas `50` como
`references_raw` do primeiro caso e deixa o segundo como residual. `Plato`
também contém `92 bis`, que não pertence à gramática atual. As nove unidades
extraídas recebem `numeric_text_before_reference_group`; não podem alimentar
automaticamente um resolvedor ou uma proposta de correção.

A seção seguinte tem o título `NUMERI PAGINARUM EDITIONIS ANTVERPIENSIS ET
OXONIENSIS.`. Seus blocos representam colunas de uma tabela, não verbetes.
O generic parser não estabelece essa mudança de ownership e conserva as
colunas numéricas como residuais. Um parser específico deve reconhecer o
limite pelo título, preservar qualificadores como `fin.` e `bis` e manter a
tabela separada das entradas nominais.

Já existe infraestrutura apropriada em `scripts/audit_pg040_concordance.py`;
reutilizá-la é preferível a adaptar uma regex de verbetes para tabelas.
O registro em `docs/historico/2026/multimodal/alphabetical_reviewed_repairs.md` descreve 59+58 pares
alinháveis pelo OCR, a primeira faixa com comprimentos desiguais e a sequência
Oxford `257, 381, 261`. Não corrigir `381` por progressão esperada. Nenhum desses
pares converte, sozinho, página editorial em arquivo físico Migne.

## PG127/750 e 753: segmentação de unidades versus hierarquia

Fontes:

- `teste/PG127/text/c1597e02-e31f-470d-a1be-12f490c436ee-750.txt`
- `teste/PG127/text/c1597e02-e31f-470d-a1be-12f490c436ee-753.txt`

O arquivo 750 começa com texto corrido latino e grego; depois inicia `INDEX IN
NICEPHORUM BRYENNIUM.`. A nota declara `Revocatur Lector ad numeros grandiores
textui insertos.`: o sufixo físico e o cabeçalho Migne não são os números
citados. Os parágrafos anteriores ficaram residuais nesta amostra, mas isso
aconteceu por falta de terminador compatível, não por descoberta robusta da
região pertencente ao índice. Um trecho narrativo contendo `, 123.` poderia
produzir falso candidato. É necessário detectar o título antes da segmentação.

`Alexius Comnenus Botaniatis imperium ægre fert, 6.` seguido de `Ambos
Constantinos Ducas ... conatur, 7.` exemplifica uma família de subentradas
temáticas. As 123 unidades preservam literais, mas não recuperam o pai dessas
subentradas. O generic profile não ativa a heurística contextual específica de
PG069. Não usar a unidade `Eum delinire conantur imperatoris ministri, 6.` como
consulta autônoma sem recuperar seu assunto.

Há continuidade entre colunas: o primeiro bloco termina em `Andronicus` e o
seguinte começa `et ejus uxor eum generum optant, 106.`. A primeira parte é
residual e a segunda recebe `leading_continuation_requires_review`. Não juntar
automaticamente pelo mero fato de serem blocos vizinhos. `Turcos obiter fu-
gat. 94.` também ilustra pontuação incompatível com o terminador padrão.

O arquivo 753 inicia `INDEX IN MANASSEM.` e repete a declaração de números
inseridos no texto. `Abrami exsilium, ibid.` é preservado com `references_raw`
literal `ibid`; não há resolução automática para o número anterior. `Defensor
Palamedis, ibid.` depende de Achilles, mas sai sem pai identificado. No final,
`Basilius II, Romani F.` fica residual para continuidade futura. Uma próxima
gramática deve separar a sequência de subentradas da escolha dos lemas pais,
preservando ocorrência e contexto sem herdar números através de mudanças de
lema ou seção não verificadas.

## PO022/313 e 318: subscritos, línguas e notas

Fontes:

- `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-313.txt`
- `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-318.txt`

A nota de 313 declara paginação entre colchetes. O OCR contém nomes siríacos
seguidos de formas como `29₈`, `58₆₋₁₀`, `93₁ ₁₁₋₁₃`, `65₇₋`, `n. 2` e
sublinhas iniciadas por travessão. O perfil adequado precisa distinguir página,
subscrito, intervalo e nota; a interpretação do subscrito como linha exige
convenção editorial verificada. A nota automática `<notas>` não deve se tornar
autoridade editorial. Nunca normalizar `29₈` para página `298`.

No arquivo 318 aparecem `ἀνάθεμα cf. 45₁₃`, `ἀξίωμα 9 n. 1.` e `τόμος 66 n. 3;
73 n. 1.`. `cf.` seguido de locator material não é automaticamente uma remissão
a outro lema. O recognizer atual procura um ponto terminal depois de `cf.` e
atravessa linhas até um `n.` seguinte, englobando verbetes distintos. Todos os
quatro candidatos de PO022 receberam `cross_reference_with_leading_unsegmented_text`
e `numeric_text_before_reference_group`; nenhum é uma extração material útil.

Recomendação: classificar essas páginas como **formato não suportado** pela
gramática literal latina, mantendo OCR e residuais no banco experimental.
Criar uma gramática de locator que aceite subscritos Unicode, notas e ranges
abertos, além de regra de início de verbete por script e continuidade de linhas.
Não converter a saída atual em associação lema–página.

## Testes e amostragem posterior

`tests/test_entry_parser_formats_misc.py` possui dez testes offline com essas
fontes: rastreabilidade de spans, impossibilidade de importação, referências
parciais de PG040 sinalizadas, `ibid` literal, continuidade de coluna pendente e
formato PO022 não certificado. Execução: **10 passed**.

```bash
.venv/bin/python -m pytest tests/test_entry_parser_formats_misc.py -q
```

Ao selecionar itens aleatórios para comparação, estratificar por formato e
flag; incluir residuais e páginas sem candidatos, para não medir apenas os
casos em que a regex encontrou um terminador. Para PG127 comparar também o
contexto pai, não apenas a sequência numérica. Para PO022 e tabelas PG040,
amostrar unidades do OCR/imagem, pois os candidatos atuais não representam a
população real de verbetes. Os `bbox` existentes não foram usados nem tratados
como medidas confiáveis.
