# Referências bíblicas e vínculos por extremidade

A [CLI de inventário](../../tools/ocr/cli/kg-scripture.cpp) funciona
localmente com um manifesto de obra, o OCR e três bancos SQLite em modo
de leitura. A [CLI de índice](../../tools/ocr/cli/kg-index-v2.cpp) usa
o mesmo [módulo](../../tools/ocr/modules/pdfocr.ocr.kg_scripture.cppm) com
`--reconcile` e permite avaliar os usos que o modelo atribuiu aos argumentos.

## Inventário sem LLM

Execute na raiz em Bash. A primeira operação valida os hashes e limites
UTF-8 do manifesto. O programa lê as páginas delimitadas do volume.

```bash
dir=$(mktemp -d)
echo "$dir"
./tools/ocr/cli/kg-scripture.cpp tools/knowledge_graph/works/PL010-piloto.json \
    > "$dir/scripture.json"
jq '{markers:[.markers[]|{reference_id,ocr_reference,indices_agree,review_required}],
     additional_candidates}' "$dir/scripture.json"
```

Use `--corpus` para a raiz dos volumes, `--scripture-dir` para o diretório
dos bancos e `--version` para a versão bíblica. Os padrões são `teste`,
`data` e `VulgClementine`. O inventário identifica marcadores locais por
`M1`, `M2` etc. Os IDs `R1`, `R2` do índice seguem a ordem do pedido ao
modelo. Compare pela localização e pelo texto, pois as ordens podem diferir.

* `scripture_citations.db` fornece grupos por volume, página física e índice
  de bloco. Para o inventário, o marcador precisa aparecer no recorte
  preparado. A posição só é resolvida quando a ocorrência é única.
* `summary_scripture_citations_v3.db` fornece menções por volume, página e
  grafia. `indices_agree` compara livro, capítulo e versículo quando há um
  registro simples e uma única menção. Ambos podem derivar do mesmo OCR.
* `canonical_bibles.db` fornece o texto da versão escolhida. Referências
  múltiplas, intervalos ou marcadores ambíguos requerem revisão.
* Uma regra adicional busca `(Esai. I, 2)` e formas análogas com capítulo
  romano de I a LXVI e versículo numérico. Os candidatos extras não recebem
  argumentos automaticamente. O detector geral continua dependendo dos
  registros de citações disponíveis.

As [leituras manuais](../../tools/knowledge_graph/scripture-readings.json)
só entram quando coincidem localizador, grafia e SHA-256 do recorte.
Em PL010, a leitura de Jo 17,3 vem da inspeção do fac-símile e permanece
separada de Jo 16,5 no OCR. O marcador impresso de Is 1,2 permanece distinto
do paralelo temático de Ex 4,22. Os offsets de `span` são em bytes UTF-8,
com fim exclusivo, no bloco preparado completo.

## Conferir o índice do GPT-5.4 sem nova chamada

```bash
./tools/ocr/cli/kg-index-v2.cpp /tmp/kg-playground.db --run 2 \
    --boundaries /tmp/PL010-bounds.json --model gpt-5.4 \
    --max-tokens 128000 --timeout 600 --replay arquivo-morfologia.json \
    --reconcile > "$dir/replay.json" || test $? = 1
jq '.result.validation.reconciliation |
    {valid,errors,recovered:.scripture.recovered_uses,link_support}' "$dir/replay.json"
```

O código 1 é esperado neste piloto. A validação estrita continua disponível.
O modo `--validate` recebe o índice isolado e retorna `.reconciliation` na
raiz. O enriquecimento local não altera o pedido, o índice do modelo nem
o cache. Se um banco estiver ausente, o replay preserva a localização
obtida do pedido e registra `scripture.database_error`. A CLI independente
exige os bancos e retorna 2 em caso de falha.

A reconciliação adiciona cada marcador ausente uma vez à projeção de
validação, preservando `usage_evidence_ids`. Um vínculo com ID de evidência
desconhecido ou pendente continua inválido. `marker_recovered` indica
localização física. O campo `semantic_support` permanece `not_evaluated`.
Confira as associações com `same_span=false`, especialmente A09 em PL010.
Não se escolhe outra evidência apenas pela proximidade.

A projeção v2 mantém dois conjuntos de IDs por relação. A comparação
usa sobreposição de intervalos no recorte de cada argumento. A distância
até a evidência mais próxima, quando existe no mesmo recorte, serve para
ordenar revisões. Mesmo uma separação de um byte não é sobreposição.
`endpoints` lista cada lado e `link_support.review_groups` agrega pelo
argumento e pelas evidências da âncora. Os índices de vínculo começam em zero.
A conferência completa dos vínculos depende da localização das âncoras e
da validade estrutural da projeção. O formato legado v1 continua limitado
à lista comum de evidências.

## PL010

No [replay verificado](PL010-scripture-replay.json), 139 de 139 âncoras
foram localizadas. Os oito usos receberam marcadores, incluindo R6 e R7
em A29. Dos 25 vínculos, 18 têm sobreposição nas duas pontas. Há 43 de 50
extremidades com sobreposição e cinco grupos para revisão. O caso A18 → A17
explica por que o relatório passou de seis para sete pendências de vínculo.
A evidência E66 de A17 antes mascarava a falta de suporte direto da âncora
de A18. Três vínculos usam o mesmo trecho de A03.
