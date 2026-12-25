# Destinos cronológicos do índice de PL027

Implementação experimental: `tools/indexing/chronicle_destination_recovery.py`, CLI
`scripts/recover_pl027_chronicle_destinations.py`. Somente leitura do catálogo e OCR;
um SQLite complementar WAL preserva candidatos, alternativas, evidências e incertezas.
Não altera registros canônicos, não usa inferência e não mapeia a continuação de Próspero.

## Convenção e fontes

A abertura do índice é o arquivo físico **582**, impresso 1155–1156:
[OCR](../../../../teste/PL027/text/83f9d54b-52f6-497d-9156-2f1f12cdac64-582.txt),
[imagem](../../../../teste/PL027/images/PL027-582.png).
`Ad numerum Eusebianum` significa numeração abraâmica. A nota explica o término
em 2015 e o início de outra série a partir de Cristo. O fac-símile remete Próspero
para **tomo LI**, embora o OCR leia II. Não é autorização para procurar esses números
como colunas impressas nem para fabricar links para PL051.

O perfil específico lê a seção **física 132–258**: abertura `CANON CHRONICUS` na
132; fechamento do texto de Jerônimo na258, seguido da introdução de Samuel.
As colunas da primeira tabela são HEBR./ASSYR./SICYON./ÆGYPT.; o ano abraâmico é
primeiro. Na região das olimpíadas, em uso no perfil desde177, o ano abraâmico é
o maior dos dois primeiros números. A transição para CHRISTUS ocorre na225,
logo após a224 encerrar os anos abraâmicos em2015. JUD. adiciona uma coluna;
o detector lê a legenda da tabela para diferenciá-la da coluna ROM.
Esses limites pertencem a esta edição e não são uma regra universal do corpus.

Conferências de desenvolvimento, realizadas pelo assistente (não amostra humana cega):

- [PL027/594](../../../../teste/PL027/images/PL027-594.png): `Ulpianus jurisconsultus,2241`.
  [PL027/245](../../../../teste/PL027/images/PL027-245.png): mesmo assunto junto ao ano
  CHRISTUS226. Esta correspondência sustenta pontualmente a conversão2241−2015.
- [PL027/213](../../../../teste/PL027/images/PL027-213.png): `ANTIOCHUS EUPATOR` entre as
  linhas abraâmicas1852 e1853. O índice cita1852; o destino físico é213.
- [PL027/253](../../../../teste/PL027/images/PL027-253.png), conferência pelo agente principal:
  CHRISTUS327–339 e OLYMP277–279 são eixos distintos. O OCR lê527 no primeiro ano.
  O mapa conserva328–339 sem transformar527 em327 e sem usar277–279 como anos de Cristo.

A referência ao nascimento de Cristo2015 tem alternativas na224 e225. Para números
acima2015, o mapa mantém `n−2015` e `n−2014` como alternativa editorial adjacente,
com penalidade de ranking. Isso não certifica uma equivalência universal entre edições.

## Algoritmo e limites

Extrai números das linhas tabulares com spans exatos; exclui prosa numérica e aparato,
inclusive quando inteiramente numéricos. Blocos desconhecidos puramente numéricos
podem entrar como candidatos, com o contexto da tabela. Exceção explícita para
aparato tipado incorretamente: apenas blocos puramente numéricos que, em conjunto,
contêm pelo menos três anos consecutivos dentro dos limites de duas páginas vizinhas
válidas. Trazem `xml_block_type_conflict`. Isso recupera362–368 na256; números
isolados em notas e aparato em prosa não são admitidos. Colunas separadas e linhas achatadas são recuperadas
por sequências locais e pelas faixas das páginas imediatamente vizinhas. O algoritmo não
usa bbox. As evidências das páginas vizinhas também têm caminho e hash. A hash registra
a origem; não é requisito de identidade de imagem nem bloqueio de navegação.

Números literais dão candidatos diretos. Anos situados entre linhas observadas na mesma
página dão candidatos aproximados, marcados `year_between_observed_rows_not_literal`.
O algoritmo não interpola arquivos ausentes ou anos fora da seção. Confusão com eixos
regnais/olimpíadas tem testes negativos; grupos claramente fora da sequência são rejeitados.

Ranking combina o ano e correspondência textual normalizada ou overlap de palavras com
pelo menos cinco caracteres, exclusivamente dentro dos candidatos numéricos. Overlap não
é identidade temática, avaliação semântica ou certificação. Todos os candidatos conservam
`certified:false`; não se transforma a soma dos scores em probabilidade.

`ibid.` não ganha antecedente por proximidade global; suas66 ocorrências e um intervalo
continuam pendentes neste módulo. A recuperação editorial existente pode ser combinada
como outra camada, sem misturar heranças nem duplicar a contagem global.

## Resultado utilizado

Saída: `data/index_catalog/pl027_chronicle_destinations_005/`.

| Medida | Quantidade |
|---|---:|
| Itens source-only de PL027 examinados |2322|
| Itens com candidato |2003|
| Links de arquivos candidatos |2076|
| Itens com múltiplos arquivos |73|
| Itens com rótulo normalizado encontrado |221|
| Itens com algum overlap de palavras |1054|
| Anos sem tabela mapeada |252|
| Referências não interpretadas |67|
| Páginas com âncoras cronológicas |123|

As categorias lexicais podem se sobrepor entre alternativas. Estas contagens medem
recuperação de candidatos; não são precisão/recall da seção. Não há transferência
canônica automática nem conclusão de que todos os verbetes estejam segmentados corretamente.

Não mapearam as páginas173,175,189,246. Exemplos:173/175 contêm leitura sistemática4xxx
em lugar do eixo1xxx;189 é leitura parcial sem o eixo abraâmico;246 omite quase todos
os números cronológicos. Isso fica pendente, sem corrigir a fonte. A188 repete anos da186
com reversão de sequência e fica sinalizada como alternativa. A continuação tardia de
Próspero exige mapa próprio, não extensão artificial da última página de PL027.

Os artefatos001–004 são intermediários de desenvolvimento e foram superados: os testes
novos impedem o erro em que olimpíadas278/279 passavam por anos de Cristo em253 e
ampliavam indevidamente a faixa da254. Use005 para consultas e comparações.

## Reprodução

```bash
python scripts/recover_pl027_chronicle_destinations.py \
  --catalog data/index_catalog/search_candidates_002/search.sqlite \
  --out data/index_catalog/pl027_chronicle_destinations_006

python scripts/index_candidate_search.py search \
  --db data/index_catalog/search_candidates_002/search.sqlite \
  --relations-db data/index_catalog/pl027_chronicle_destinations_005/relations.sqlite \
  --query 'Ulpianus jurisconsultus' --limit 5 --candidate-limit 10

python -m pytest -q tests/test_chronicle_destination_recovery.py
```

Use pasta nova. `relations.sqlite` é compatível com a busca existente; `tables.jsonl`
registra anos/spans/hashes por arquivo, `items.csv` inclui todos os examinados, e
`summary.json`/`report.md` descrevem o ganho. O código, fontes e spans ficam disponíveis
para repetir depois de corrigir o OCR. Os14 testes incluem leitura somente para consulta,
proveniência, eixo cronológico, ambiguidade2015, referências não interpretadas e regressões reais.
