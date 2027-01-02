# POC de delimitação com resumos v2 e referências externas

O [kg-boundaries.cpp](../../tools/ocr/cli/kg-boundaries.cpp) produz um relatório
JSON com as páginas, sinais de transição, candidatos, impedimentos e um manifesto
provisório quando há dados suficientes. Executar na raiz do pdfocr. Os bancos
são abertos em modo somente leitura. Nenhuma inferência é feita.

## Reproduzir o piloto

```bash
work=$(mktemp -d)
./tools/ocr/cli/kg-boundaries.cpp \
    --volume PL010 --work PL010_contra_arianos_auxentium \
    --run 22 --cross-check > "$work/relatorio.json"
jq '{first,last,end_method,candidates,blockers}' "$work/relatorio.json"
jq '.pages[] | [.page,.summary.ocr_match,.signals]' "$work/relatorio.json"
jq '.cross_references.index_hints, (.cross_references.scripture[] |
    select(.alternative_for_review))' "$work/relatorio.json"
jq -e '.manifest // empty' "$work/relatorio.json" > "$work/obra.json" &&
    ./tools/ocr/cli/kg-work.cpp "$work/obra.json" --model demo --dry-run > "$work/pedido.json"
```

O comando de fronteiras retorna 0 quando há uma proposta para revisar, 1 para
um relatório sem manifesto e 2 para parâmetros, localização ou leitura inválidos.
Examinar `blockers` e `pages[].signals`. Mesmo com código 0, o campo
`review_required` permanece verdadeiro. Os resumos e os cruzamentos ficam fora
do manifesto enviado ao [playground](kg_work_cpp.md).

## Regras e limites

- O índice fornece os nomes de arquivo. Na falta de fim utilizável, a POC
  estima o fim pela página anterior ao próximo início físico maior ou pela
  última página do volume. Sem início localizado, a execução para. Uma página
  vizinha de cada lado, quando disponível, ajuda a revisar a fronteira.
- `--run` fixa a execução dos resumos. Sem ele, a seleção por página prefere
  a geração atual elegível e depois a mais recente. Aceita `valid` e
  `metadata_pending` sem contaminação. Confere o texto de `ocr_results` com
  os bytes do XML pelo ID histórico, volume e página. Os hashes dos resumos
  são registrados, sem recálculo. Lacunas, resumos sem confirmação histórica
  e mistura de execuções no intervalo bloqueiam o manifesto.
- Exige um único bloco elegível de até 768 bytes com todas as palavras do
  título (pelo menos duas distintas) numa página com `work_start` da chave.
  A comparação ignora caixa e ordem. O índice já influencia os resumos v2.
  O encontro do título é uma heurística e pode falhar em variantes ou títulos
  divididos em vários blocos.
- Seleciona tipos de corpo, título, seção, rubrica e citação a partir do título.
  A busca de rubricas latinas reconhece linhas de até 200 bytes com EXEMPLUM,
  EPISTOLA, RESPONSIO, CONFESSIO ou APPENDIX em maiúsculas. A nova seção inclui
  o marcador inicial. O fim usa o último bloco selecionado no intervalo.
  Revisar autoria, notas, transições internas e eventuais omissões. Os bytes
  referem-se ao bloco preparado por `kg-work`, com verificação de hashes e
  fronteiras de grafema pelo ICU.
- Caminhos alternativos usam `--index`, `--summaries`, `--history` e `--corpus`.

## Cruzamentos opcionais

Com `--cross-check`, o índice alfabético e a Bíblia acrescentam pistas ao
relatório sem mudar a seleção dos blocos. Os caminhos podem ser ajustados por
`--alphabetical` e `--bible`.

**Índice alfabético.** A busca considera o volume e procura pelo menos dois
termos da rubrica com cinco ou mais bytes em um fragmento de verbete de até
300 bytes. Retorna até cinco verbetes por rubrica. Em PL010 o índice possui
318 entradas e 7.499 referências sem arquivo de destino resolvido. Uma
coincidência lexical não demonstra equivalência entre coluna e página física.

**Bíblia.** A POC procura referências normalizadas de `static_analysis_json`
cuja grafia original aparece uma única vez dentro do trecho. Consulta o início
da referência na versão escolhida com `--version` (padrão `VulgClementine`).
O [mapa de livros](../../tools/knowledge_graph/bible-books.json) é uma cópia
de `CANONICAL_TO_CSV` de [verse_lookup.py](../../tools/scripture/verse_lookup.py).
Para levantar possíveis erros, compara até 220 bytes anteriores à referência
com versículos do mesmo livro. Sinaliza uma alternativa com oito ou mais
palavras distintas em comum, cobertura de pelo menos 75% do vocabulário
do versículo e ganho superior a 25 pontos percentuais sobre a referência
indicada. São limiares exploratórios. Não há correção automática, alinhamento
entre idiomas ou verificação de todo o intervalo de versículos.

## Resultado de PL010 em 26/12/2026

Os nove XML de 306 a 314 coincidiram com o histórico. O primeiro `work_start`
em 307 introduz a *Admonitio*. O título da obra foi encontrado em 309/b6 e a
rubrica interna em 313/b4 no byte 263. A proposta termina em 313/b6, byte
2001. A comparação posterior com o manifesto manual confirmou os 23 trechos,
incluindo seções, offsets e hashes. A POC foi desenvolvida conhecendo este
exemplo e ainda precisa ser avaliada em outras obras.

Dois verbetes (`PL010:entry:0005` e `PL010:entry:0198`) coincidiram com a
rubrica do anexo. Oito referências bíblicas foram localizadas. Em 313/b6,
o OCR traz *Joan. xvI, 5*. O texto anterior se aproxima de João 17,3 na
Vulgata Clementina. Conferir o fac-símile antes de atribuir a diferença à
edição ou ao OCR.

A regressão sintética roda com `./tools/ocr/tests/kg-boundaries.cpp`.
Para comparar o relatório com a referência local após gerar a proposta, usar

```bash
jq -e --slurpfile ref tools/knowledge_graph/works/PL010-piloto.json \
    '.manifest == $ref[0] and (.cross_references.scripture | length) == 8
     and (.cross_references.index_hints | length) == 2' "$work/relatorio.json"
```
