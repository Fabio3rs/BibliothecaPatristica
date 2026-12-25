# Formatos observados no piloto mecânico: PG148, PG113 e PG066

Inspeção offline em 2026-11-05 de oito arquivos OCR. Executado
`parse_page(..., profile="generic-literal-experimental", volume=volume)` sem
consultar destinos do SQLite, sem API e sem usar bbox. A inspeção abaixo é textual:
não foi feita nova conferência visual de fac-símiles nesta rodada. Todos os
resultados continuam candidatos com `unvalidated_profile`, não importáveis.

## Resultados do reconhecedor genérico

| Volume/físico | Unidades candidatas | Resíduos | Cobertura sintática |
|---|---:|---:|---:|
| PG148/736 | 154 | 2 | 98,49% |
| PG148/739 | 144 | 0 | 100,00% |
| PG113/644 | 92 | 4 | 97,56% |
| PG113/653 | 304 | 6 | 99,88% |
| PG113/655 | 151 | 1 | 99,34% |
| PG113/660 | 140 | 1 | 99,98% |
| PG066/903 | 137 | 2 | 98,55% |
| PG066/904 | 191 | 0 | 100,00% |

Contagens são unidades encerradas pelo reconhecedor, não verbetes corretos.
Cobertura mede caracteres consumidos; pode chegar a 100% com atribuições erradas.
Não calcular precisão ou recall editorial a partir desta tabela.

## PG148: analítico misto com qualificadores e subentradas

Fontes:
`teste/PG148/text/79272189-68c8-4eb5-8750-68e3fa413902-736.txt` e
`teste/PG148/text/79272189-68c8-4eb5-8750-68e3fa413902-739.txt`.
Contêm lemas latinos/gregos, remissões, descrições subordinadas e notações
`not.`, `cum not.`, `in not.`, `ibid.`. Entradas simples como `Cavaler, 18.`
funcionam, mas o perfil não suporta os qualificadores de nota:

- 739, linhas 25: `Chalcocondyles, 454 not. Vide Laonicus.` vira uma unidade de
  remissão; a ocorrência material 454 não fica em `references_raw`.
- 739, linhas 32–33: `Chamdrenus, 229 not.` é unido indevidamente a
  `Χαρακτηρίζειν, 972.`; somente 972 é reconhecido como referência da unidade.
- 739, linhas 37–39: referências 116 `in not.` e 803 `cum not.` ficam no texto
  agregado à entrada seguinte `Χάρτης χρόνος, ibid.`.
- 739, linhas 13–16: `Cephallenia`, `Cephalleniæ comes` e a descrição seguinte
  exigem decidir hierarquia; limites de grupos numéricos não resolvem isso.

Esses casos recebem `numeric_text_before_reference_group` e/ou aviso de remissão,
mas o leitor do resultado deve verificar atribuição, não apenas ausência de resíduos.
Recomendação: perfil de gramática literal de referências com qualificadores de nota,
mantendo subentradas e remissões distintas. Não expandir `ibid.` sem contexto seguro.

## PG113: ao menos três famílias de índice

Fontes `teste/PG113/text/2f4397d9-e241-4525-8b50-7eec2130d78b-{644,653,655,660}.txt`.

- 644, cabeçalho linhas 3–12: índice de assuntos dos livros *De thematibus* e
  *De administrando Imperio*, com declaração de números destacados no texto.
  `Aaron Arabum princeps, 75. Ejus filii ... 76.` é separado em duas unidades
  literais; o vínculo hierárquico entre ambas não é produzido pelo perfil genérico.
  `Achaia. V. Peloponnesus.` fica residual porque `V.` não é reconhecido como remissão.
  `79 et 80` também fica residual: a gramática aceita vírgulas, não essa conjunção.
- 653: nomes próprios com listas curtas e listas quebradas entre linhas. Os casos
  `Rastotza, 96.` (linha 184), `Rhamble, 80.` (185) e `Roma, ... 147.` (205–207)
  são três unidades distintas e conservam suas listas. Letras isoladas em parágrafos
  (`N`, `O`, `P`, etc.) ficam residuais; não devem ser tratadas como lemas.
- 655: cabeçalho `IN EXCERPTA DE LEGATIONIBUS`, novo contexto editorial. A página
  começa com `manorum) ... 158.`, fragmento vindo de outra página. O reconhecedor
  preserva e sinaliza início em minúscula, sem inventar seu lema anterior.
  `Arma ... 185 Ab armis ...157.` demonstra perda de pontuação e concatenação.
- 660: assuntos narrativos e descrições subordinadas, incluindo várias proposições
  de `Maniach`, `Maximinus` etc.; separar unidades materiais não equivale a separar
  lemas independentes. O estado de seção não pode ser herdado de 644 sem evidência.

Priorizar PG113/653 para uma comparação aleatória de nomes/listas. Para as demais,
avaliar também contexto herdado, hierarquia e continuidades. A declaração Lupareana
de outra seção de PG113 não autoriza interpretar estes números globalmente.

## PG066: transição interna, autores e frequência de citações

Fontes `teste/PG066/text/da314370-9aaa-43c1-a5df-dfa21fc745b4-{903,904}.txt`.

- 903, linhas 127–128: um cabeçalho interno `INDEX AUCTORUM.` e o subtítulo
  `Qui in notis ad Synesium citantur, illustrantur, emendantur.` introduzem autores
  após verbetes de assuntos. O cabeçalho corrente no topo já diz INDEX AUCTORUM,
  portanto não basta aplicar o título do topo a toda a página.
- 903, linha 148: `Aristoteles. 8 passim ; 13. 16. 18.` fica residual. Usa ponto
  entre lema e números e ponto/ponto-e-vírgula como separadores de localizadores.
- 904, linhas 5–6: começa com uma lista sem lema (`19 passim; ... 49.`), compatível
  com continuação, que não deve gerar um autor novo.
- 904, linhas 13–14: `Auctor lib. De mundo, 36 bis.` é unido indevidamente a
  `Augustinus, 9, 15, ... 78.` por falta de suporte a `bis`.
- 904, linhas 31–35 e 171–176: `bis`, `sexies` e `passim` dentro de listas de
  Cicero, Clemens, Plato e Plautus. O reconhecedor pode guardar só a cauda da lista
  em `references_raw`; números anteriores ficam dentro do texto candidato e recebem aviso.

É necessário perfil de listas qualificadas preservando frequência literalmente,
mais continuidade entre páginas e reconhecimento de título interno. Não converter
`bis` em duas novas referências por inferência nem usar cabeçalho Migne como destino.

## Próximo passo seguro

Executar em banco experimental separado é útil para inventariar falhas e selecionar
amostras, mantendo o perfil genérico explicitamente não validado. Estratificar a
amostra por volume, família de formato e avisos; incluir candidatos sem avisos para
detectar erros silenciosos. Rever fac-símile, OCR original, candidato e registro antigo
lado a lado. O perfil PG069 não deve ser aplicado indiscriminadamente a estes volumes.

As transições PG113/666 e PG066/906 para `ORDO RERUM` são documentadas em
`docs/historico/2026/multimodal/alphabetical_reviewed_repairs.md` (linhas 873–877); não foram reexaminadas neste
subconjunto. A expansão deve conservar fronteiras, sem incorporar ORDO ao índice alfabético.
