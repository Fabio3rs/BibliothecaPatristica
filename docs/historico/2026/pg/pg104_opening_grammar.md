# PG104: convenções nas aberturas dos índices

Análise de 2026-11-07. Implementação: `tools/indexing/pg104_opening_grammar.py`.
Nenhum banco de origem foi alterado. A extração depende dos arquivos OCR atuais;
o catálogo antigo só foi consultado para comparação de ocorrências.

## Fontes e conferência

| Fonte | Evidência | Conferência |
| --- | --- | --- |
| `teste/PG104/text/e9eabad1-5b62-4dd4-a0de-cdb99e55fd81-777.txt` | `INDEX RERUM ET VERBORUM MEMORABILIUM QUÆ IN PHOTII BIBLIOTHECA REPERIUNTUR.` e `Revocatur lector ad numeros grandiores textui Latino intermistos.` | OCR e fac-símile `teste/PG104/images/PG104-777.png` |
| `teste/PG104/text/e9eabad1-5b62-4dd4-a0de-cdb99e55fd81-806.txt` | `INDEX ANALYTICUS RERUM NOTABILIORUM QUÆ IN SYNTAGMATE INVENIUNTUR.` e `Revocatur lector ad numeros crassiores textui Latino insertos.` | OCR e fac-símile `teste/PG104/images/PG104-806.png` |
| `teste/PG104/text/e9eabad1-5b62-4dd4-a0de-cdb99e55fd81-809.txt` | Final da sequência alfabética do Syntagma, incluindo `Zachariam patrem Joannis præcursoris ... 455.` | OCR; não conferido visualmente nesta rodada |
| `teste/PG104/text/e9eabad1-5b62-4dd4-a0de-cdb99e55fd81-810.txt` | `ORDO RERUM QUÆ IN HOC TOMO CONTINENTUR.` e catálogo iniciado por `BIBLIOTHECA (CONTINUATIO).` | OCR; não conferido visualmente nesta rodada |

A instrução de 777 remete aos números maiores intercalados no texto latino;
a de 806 remete aos números mais grossos inseridos no texto latino. Elas não
autorizam usar os números correntes dos cabeçalhos PG. A página 806 ilustra o
risco: o OCR do cabeçalho contém `1513` à direita; o fac-símile mostra `1518`.
Isso não altera a instrução de buscar a numeração interna do Syntagma.

São duas famílias editoriais separadas:

- **Bibliotheca, físicos 777–805:** números com letras literais `a/b`, além de
  remissões `ibid.`, `v.`, `cf.`, números sem letra e referências `cod.`.
- **Syntagma, físicos 806–809:** listas numéricas internas, continuações,
  `ibid.` e qualificadores como `seqq.`. O mapa da Bibliotheca não se aplica.
- **Ordo rerum, 810 em diante:** novo material editorial; o perfil é encerrado.

O aviso não dá nome à edição histórica nem define explicitamente o significado
tipográfico de `a/b`. Esses campos ficam desconhecidos. O perfil existente
`docs/examples/literal_target_links/pg104_photius_ab.json` documenta títulos e
marcadores de destino em PG103/PG104; não se acrescentou nova inferência de mapa.

## Algoritmo mecânico

`analyze_opening(raw, source='')` exige título nominal e aviso editorial nos
blocos de cabeçalho/nota/outro. Retorna `recognized`, `not_recognized` ou
`boundary`, com namespace, texto literal, spans e SHA-256 da fonte. Uma citação
do aviso dentro de prosa ou o cabeçalho corrente `INDICES ANALYTICI` não abrem
uma seção. Reconhece `grandiores/crassiores` e `intermistos/insertos` com espaços
e quebras de linha; não corrige palavras arbitrariamente por fuzzy.

`parse_index_page(raw, source, physical, opening=None)` aceita a abertura da
seção como contexto. Uma abertura diferente presente na página substitui esse
contexto; `ORDO RERUM` encerra-o. O chamador deve fornecer limites explícitos;
o parser não propaga um estado automaticamente pelo volume inteiro.

Para Bibliotheca, reutiliza `subdivision_clause_recovery.candidates`: reconhece
pares número/letra e listas, preservando o proprietário de cada cláusula e os
spans literais. Uma linha vazia reinicia a atribuição de proprietário; uma
quebra simples não reinicia, pois pode ser hifenização ou continuação. Isso
impede que `Agapius hær. cod., 179.` contamine a entrada seguinte, separada por
parágrafo, `Agapius ... 352 a.`.

`literal_target_links.interpret_group` tokeniza as listas completas. Em
`574 a, b.`, o segundo token continua com número desconhecido: não se inventa
herança. `17 a Phoca`, números no proprietário, `cod. 152 a.`, listas
incompletas e remissões intervenientes permanecem resíduos ou diagnósticos.
Cláusula reconhecida não é sinônimo de lema principal reconstruído.

Para Syntagma, reutiliza `missing_latin_region_parser.parse_region_page`, com
namespace explícito `PG104:Syntagma:Latin-internal-number`. A saída conserva
listas numéricas e flags de segmentação; não atribui páginas físicas, não resolve
herança e não usa o localizador `a/b`. A interpretação detalhada desses tokens
fica pendente, embora o texto possa ser exposto como candidato pesquisável.

Os corpos de todos os blocos são particionados entre cláusulas e resíduos,
incluindo espaços e cabeçalhos. Diagnósticos podem sobrepor resíduos, mas não
entram novamente na soma. XML exterior aos blocos não entra no denominador;
essa conservação não prova que o OCR contém todo o impresso.

## Execução e números

Interface para o runner comum, sem dependência de banco anterior:

```python
from pathlib import Path
from tools.indexing.pg104_opening_grammar import analyze_opening, parse_index_page

root = Path('teste/PG104/text')
opening_path = next(root.glob('*-777.txt'))
opening = analyze_opening(opening_path.read_text(), str(opening_path.resolve()))
for physical in range(777, 806):
    source = next(root.glob(f'*-{physical}.txt'))
    page = parse_index_page(source.read_text(), str(source.resolve()), physical, opening)
    print(physical, len(page['entries']), page['accounting'])
```

Para Syntagma, repetir com abertura 806 e intervalo `range(806, 810)`.
Os padrões de arquivo acima foram únicos na execução local; o runner deve
rejeitar ambiguidades em vez de escolher silenciosamente outra digitalização.

| Escopo | Páginas | Cláusulas candidatas | Caracteres nos corpos | Atribuídos | Residuais |
| --- | ---: | ---: | ---: | ---: | ---: |
| Bibliotheca | 29 | 4.214 | 195.847 | 136.906 | 58.941 |
| Syntagma | 4 | 377 | 27.057 | 23.701 | 3.356 |

Comparação somente de leitura com
`data/index_entry_parser/global_targets_20261106_004/volumes/PG104/groups.jsonl`:
dos **3.237** grupos `literal_subdivision_selected`, **3.207** têm o mesmo span,
referência e proprietário; **30** não são reconstituídos com o mesmo span.
Não houve proprietário divergente nas ocorrências coincidentes. Esses 30 não
foram copiados do banco antigo: vários eram recuperados após recortes de outros
parsers, enquanto o OCR integral inclui `ibid.`, `cod.` ou números sem letra
antes da cláusula. Exemplos: `Orbem circumfluit, 44. Æthiopicus, 330 b.` em
796; `Ambitus mœnium, ibid. Magnarum domorum opulentia, 65 a.` em 800.
Permanecem explícitos para uma futura gramática de fronteiras e herança.

Os 4.214 candidatos novos e os 3.237 históricos não são conjuntos equivalentes:
a execução atual lê todos os blocos das 29 páginas, em vez de apenas resíduos
previamente recortados. Portanto a diferença não é uma medida de recall, nem
garante novos verbetes corretos. A conferência visual feita aqui valida as duas
aberturas e convenções, não a totalidade das atribuições.

Testes reexecutáveis:

```sh
.venv/bin/python -m pytest -q tests/test_pg104_opening_grammar.py
```

Cobrem abertura, conservação, dois namespaces, mudança de seção, `a/b` sem
herança silenciosa, cláusulas consecutivas, parágrafos, negativos numéricos e
prosa que contém abreviações. As fontes OCR e os fac-símiles não são editados.
