# PG058: localizador de paginação entre colchetes

Implementação: `tools/indexing/pg058_priority_targets.py`.
Versão: `pg058-bracket-priority-targets-v1`.

## Convenção comprovada na abertura

Fonte: `teste/PG058/text/74f6b307-de86-4df2-84b5-d4663b55a7f6-394.txt`.
Fac-símile conferido: `teste/PG058/images/PG058-394.png`.

A abertura **INDEX VERBORUM, LOCUTIONUM ET VARIARUM LECTIONUM** explica
`Init.`, `a. m.`, `c. m.`, `p. m.` e `pr. f.` como posições na página
editorial, e encerra: **“Cæterum paginæ per textum inter uncos requirendæ sunt.”**
O OCR atual lê variantes imperfeitas de *paginæ*, *mediam* e *uncos*; o algoritmo
preserva o bloco OCR literal completo e seus offsets como evidência, sem o
sobrescrever com esta transcrição visual. A declaração abrange os índices
seguintes, inclusive **INDEX RERUM MEMORABILIUM**.

A numeração alvo está dentro do texto, em colchetes. Não corresponde às colunas
PG no cabeçalho. Ela começa em PG057 e continua em PG058. Assim uma referência
pequena no índice de PG058 pode corretamente levar a um arquivo de PG057.

## Algoritmo e limites reproduzíveis

1. Selecionar apenas registros `index_entry` originários de PG058, físicos394–422.
   O catálogo atual possui 2.502 registros dessa seção; todos têm namespace antigo
   `unknown`. Não aplicar a regra a todos os índices gregos ou a todo número PG058.
2. Relê-se a abertura394 para registrar o bloco literal com sua proveniência.
3. Ler os arquivos existentes PG057/25–395 e PG058/9–328 em ordem física. O final
   PG058/328 é cortado antes de `Quæ sequuntur ex Montef. excerpta sunt.`, pois
   esse adendo repete números de outra passagem. Não derivar arquivos por offset.
4. Extrair números entre colchetes de `texto_principal` e `nota_marginal`, nunca
   de cabeçalhos, notas explicativas do OCR ou aparato crítico.
5. Reconstruir a cadeia crescente dominante: no máximo18 números e16 arquivos
   entre âncoras sucessivas. Um número OCR que salta de uma sequência400 para157,
   por exemplo, não deve virar destino157. A cadeia é determinística, inclusive
   desempates. Marcadores repetidos a até4 arquivos da cadeia são alternativas
   explícitas, sem correção silenciosa de dígitos.
6. Número observado: arquivo literal mais possíveis arquivos de continuação até
   a próxima âncora. Número ausente: intervalo delimitado por âncoras dos dois
   lados, a no máximo9 números de cada lado e12 posições físicas entre elas.
   Nunca extrapolar além do corpo ou inventar número de destino.
7. Arquivos de texto grego têm ranking maior que eventuais páginas latinas
   intercaladas. As latinas permanecem alternativas de menor score, marcadas como
   possível tradução paralela. `init./c.m./…` continuam como evidência literal,
   sem pretender localizar a coordenada dentro da imagem.
8. A última página editorial845 inclui sua continuação até o encerramento
   documentado em PG058/328. `ibid.` sem contexto explícito fica pendente;
   referências acima de845 não são reinterpretadas automaticamente.

O mapa guarda hashes atuais de fontes, spans, blocos, snippets, parâmetros,
marcadores rejeitados e os limites editoriais. Hashes são proveniência, não
bloqueio à reextração depois de corrigir OCR. Se a abertura/encerramento sumir ou
não houver sequência suficientemente sustentada, informa-se erro de fronteira
em vez de utilizar uma paginação desconhecida.

## Resultado delimitado antes da incorporação

Consulta somente leitura ao catálogo consolidado, em2026-11-07:

| População | Registros | Com novos candidatos | Sem novos candidatos |
|---|---:|---:|---:|
| Todos os registros PG058 nessa seção | 2.502 | 2.495 | 7 |
| Registros antes sem nenhum candidato | 2.113 | 2.108 | 5 |

A segunda população produz **5.852 ligações**. 1.267 registros recuperados têm
somente1–2 arquivos candidatos. Referências compostas podem reunir mais arquivos
(até15 nesta população), sem truncamento artificial das alternativas.

O corpo fornece767 marcadores;706 ficam sustentados pela cadeia e61 ficam no
relatório de rejeitados. Há candidatos literais ou intervalos delimitados para
os845 números editoriais. Isso mede recuperação de candidatos; não comprova
que cada referência pertence ao lema correto nem que o OCR extraiu todos os
verbetes impressos. Os campos de incerteza preservam essa distinção.

As sete referências fora do corpo são856,875,857,1027,856,850 e855. Duas já
possuem candidatos antigos; o novo localizador não os endossa nem os apaga.

## Conferências visuais independentes do mapa

- **PG058/394:** abertura e convenção `inter uncos`, com índices subsequentes.
- **PG057/50:** marcador[44] no corpo; o aparato na mesma imagem registra a
  variante `ἀγαθῶν` / `ἀρετῶν`. É a página recuperada para `44 c. m.` no primeiro
  registro do catálogo, cujo proprietário ainda contém outras cláusulas. Isso
  confirma o destino de44, sem aprovar a segmentação desse proprietário.
- **PG058/327:** os marcadores[843], [844] e[845] estão impressos no corpo da
  HomiliaXC. O cabeçalho tem791/792; a diferença demonstra por que o mapa genérico
  de colunas não serve para esse índice.

Fixtures de evidências: `docs/fixtures/index_rebuild/pg058_bracket_targets.json`.

## Integração e testes

Contrato reutilizável: `eligible(entry)`, `build_map(root)`,
`locate(entry, mapping)` e `diagnose(entry, mapping)`. O diagnóstico contabiliza
localizadores explícitos e quantos têm candidatos, além dos motivos pendentes.
O mapa é cacheável em JSON e pode ser compartilhado pelo executor de campanha.
Nenhuma função modifica OCR, banco canônico, banco de versões ou catálogo.

```bash
.venv/bin/python -m pytest -q tests/test_pg058_priority_targets.py
```

Nove regressões cobrem salto numérico, repetição de marcador, intervalo ausente,
continuação, deduplicação, `ibid.` não demonstrado, escopo negativo, intervalo
excessivo, referência fora do corpo e continuação da última página.

## Revisão dos localizadores compostos após a integração

Foram examinados os2.502 `reference_raw` completos, sem depender apenas de uma
amostra. Não existe intervalo explícito `n–m`, `n-m` ou `n—m` nessa população.
Não foi encontrada numeração secundária de nota/linha dentro desses campos.

Há291 registros contendo `not.`; em23, outro número aparece depois de `not.`.
Todos esses números seguintes carregam seu próprio qualificador de página,
como `608 pr. f. not. 624 pr. f.`: são as páginas608 e624, com indicação de nota
na primeira, e não a nota624 da página608. A abertura e o fac-símile394 já
conferido mostram justamente esse exemplo no verbete `ἀγγελικὴ πολιτεία`.

Uma verificação independente removeu de cada campo a gramática
`n (init. | a. m. | c. m. | p. m. | pr. f.) [not.]`, permitindo espaços e quebras
de linha. Restou apenas `127 m. init.`, que mantém um único número de página e
um qualificador irregular, já preservado sem resolução de posição pelo
localizador. Portanto esta revisão não modifica candidatos nem as contagens
incorporadas. Duas regressões adicionais protegem esses dois casos. Esta
constatação descreve o snapshot atual; não autoriza interpretar futuros números
de notas ou intervalos com a mesma regra sem revisar sua gramática.
