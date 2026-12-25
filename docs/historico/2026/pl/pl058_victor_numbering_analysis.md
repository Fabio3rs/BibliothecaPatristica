# PL058: índice de Victor, números repetidos e notas deslocadas

Análise dirigida de 2026-11-06, sem inferência e sem alterar OCR ou bancos originais.
Resultado vigente: `data/index_entry_parser/section_maps_pl058_victor_001/section_ends_v3_final/`.
Os diretórios anteriores na mesma pasta são diagnósticos intermediários, não resultados cumulativos.

## A convenção editorial identificada

O fac-símile **566**, colunas impressas1123–1124, inicia o índice no meio da página,
abaixo de uma cronologia. Seu aviso diz que **55–64 estão duplicados**. A nota de
rodapé remete expressamente às explicações das colunas179–180 e275.

Essas explicações foram localizadas pelos cabeçalhos e conferidas nas imagens:

- **Arquivo94**, colunas179–180, antes do prólogo: as notas da edição Sirmondiana,
  anteriormente separadas do texto, foram colocadas sob o texto; sua paginação foi
  preservada em caracteres grossos. A imagem mostra **1** no texto e **61** na nota
  na mesma página. O OCR lê o primeiro como `I`.
- **Arquivo142**, coluna275, nota antes de `NOTÆ ET OBSERVATIONES...`: os números
  seguintes até90 devem ser procurados nas notas sob a História, nas colunas179–259
  desta edição. O aviso também explica que um índice bíblico foi omitido e anuncia
  sua substituição por um índice geral da Patrologia. A nova seção começa com99.
- **Arquivo139**: a `NOTITIA PROVINCIARUM ET CIVITATUM AFRICÆ` começa novamente
  com55, depois de uma seção que apresenta62–64 no arquivo138.

Portanto, **não se deve construir uma sequência numérica monotônica única para
Victor**. A paginação contínua de Migne, os números do texto e os números das notas
são camadas diferentes. O reinício55 na Notitia e a transposição das notas são
convenções impressas; não são defeitos que devam ser corrigidos no OCR.

O intervalo91–98 é tratado apenas como lacuna operacional entre o90 mencionado e o99
observado. Não declaramos equivalência exata com as “novem” páginas citadas no aviso,
nem inventamos arquivos ausentes. Consultas nesse intervalo permanecem em revisão.

## Pilotos iniciais delimitados (baseline final_v2)

Quatro perfis reutilizam `experiment_pl_section_map.py`, versão `pl-section-map-v2`,
com âncoras literais únicas, hashes de OCR e imagens, e limites regionais. O código
coleta o marcadorN+1 para fechar a janela; não transforma o último marcador observado
em um destino completo sem limite final.

| Segmento | Números consultados | Janelas delimitadas | Arquivos candidatos |
|---|---:|---:|---|
| Passio / início da Homilia |54–57|4|135–137|
| Admonitio in Notitiam |62–63|2|138|
| Notitia de bispos |55–59|5|139–142|
| Notas deslocadas |61–64|1|94–95; demais pendentes|

Todos os limites das12 janelas foram conferidos no fac-símile e reencontrados no OCR.
Isso confere os **marcadores**, não a atribuição de cada referência ao verbete.
As janelas preservam os dois arquivos quando um número atravessa uma página.

Exemplo de ambiguidade real:

| Número | Segmento textual | Segmento Notitia |
|---|---|---|
|55|135–136|139|
|56|136–137|139–140|
|57|137|140|

A presença de apenas uma ramificação delimitada para58–64 não significa que exista
um destino único. A campanha preserva o estado `duplicated_number_alternatives_pending`
para **todos** os55–64, inclusive quando algum marcador da outra ramificação não foi
recuperado. Não há escolha automática por nome, proximidade ou número de candidatos.

## Estatísticas iniciais sem dupla contagem

A população disponível do survey contém **5.540 ocorrências**, em **3.899 grupos**,
entre os arquivos567–591. São ocorrências da extração anterior, não uma transcrição
independente completa da seção.

- **780 ocorrências** recebem ao menos uma janela candidata nesta rodada.
- **768** dessas780 pertencem à faixa duplicada55–64 e permanecem ambíguas.
- **390** já possuem duas ramificações distintas delimitadas visualmente.
- **860 ocorrências**, ao todo, usam55–64; a regra editorial impede sua promoção.
- **12 ocorrências** usam54 e recebem a janela135, ainda sem certificação do proprietário.
- **31 ocorrências** usam91–98 e recebem diagnóstico da lacuna editorial.

Os totais dos quatro perfis **não devem ser somados**: cada execução lê a mesma
população. `combined_links.json` consolida pelo ID da ocorrência, verifica igualdade
da fonte e mantém todas as ramificações. Nada foi importado ou aplicado ao banco.

## Problemas de cobertura encontrados

1. **566:** o OCR contém a abertura e verbetes, mas o survey não contém grupos dessa
   página. A execução de origem precisa ser ampliada; ausência de grupo não significa
   ausência de índice.
2. **592:** o fac-símile contém **nove verbetes finais de Victor**, de `Ziggenses` a
   `Zurintia`, acima do título `INDICES IN SIDONIUM`. O OCR atual omite esse trecho e
   começa nas entradas de Sidonius. O piloto encerra591 e registra explicitamente
   essa incompletude. O cabeçalho corrido592 já diz Sidonius, embora a parte superior
   ainda pertença a Victor.
3. **96:** o marcador63 das notas está impresso entre `Tertullianus` e `in Apologetico`,
   mas não aparece no OCR examinado. A âncora nula bloqueia as janelas62 e63 das notas.
4. **97:** o marcador65 das notas está impresso antes de `De Odoacro`; o OCR examinado
   não conserva esse trecho. A janela64 das notas permanece bloqueada.
5. **137:** o OCR apresenta59 em `tua59sunt` (com espaços na fonte). A leitura não foi
   confirmada na imagem consultada; o perfil da Passio termina57, usando58 apenas
   como limite. Não há interpolação de59–61 nessa ramificação.

Os problemas de OCR foram apenas registrados. Versões alternativas e correções da
fonte ficam para uma etapa específica; nenhuma fonte foi sobrescrita.

## Reprodução

```bash
python scripts/experiment_pl058_victor_maps.py \
  --out data/index_entry_parser/pl058_victor_replay_003 \
  --compare-to data/index_entry_parser/section_maps_pl058_victor_001/final_v2
```

O script é uma composição pequena dos mecanismos existentes, sem duplicar a leitura,
validação ou localização. Aceita `--root` e `--survey`; exige diretório novo. Os perfis
estão em `docs/data/`: Passio e notas continuam em `v1`; Admonitio e Notitia usam
`pl058_victor_admonitio_v2.json` e `pl058_victor_notitia_v2.json`.

Para executar um segmento isoladamente:

```bash
python scripts/experiment_pl_section_map.py \
  --profile docs/data/pl058_victor_notitia_v2.json \
  --out data/index_entry_parser/pl058_notitia_replay_003
```

Após corrigir OCR de **destino**, a leitura recalcula hashes e reancora os literais.
Após corrigir OCR do **índice**, é necessário reexecutar a extração e gerar um survey
atualizado antes de repetir esta campanha; o localizador não fabrica ocorrências
faltantes. Imagem alterada invalida a prova visual. Acrescentar as âncoras63/65 requer
conferir e registrar os literais na fonte corrigida; não basta encontrar os mesmos
algarismos em outra citação.

Artefatos por segmento: `map.json`, `links.json`, `anchors.json`, `proofs.json`,
`sources.json`, `config.json`, `summary.json`. A composição gera `campaign.json`,
`combined_links.json` e `summary.json`. A auditoria visual dirigida foi registrada em
`data/index_entry_parser/section_maps_pl058_victor_001/visual_review.json`.

Validação: **15 testes passaram** (8 do mecanismo compartilhado e7 da composição,
incluindo duplicatas, fonte obsoleta e snapshots incompatíveis); a execução integral dos
quatro perfis validou hashes/spans e as asserções de conservação das ramificações.
Esta é uma amostra dirigida, não estimativa de precisão ou recall do volume.

## Ampliação v3: limites finais de seção

Os fac-símiles139 e142 foram conferidos novamente. O texto da Admonitio continua
no topo139 e termina antes do título `NOTITIA / PROVINCIARUM ET CIVITATUM AFRICÆ.`.
A Notitia termina142 antes de `NOTÆ ET OBSERVATIONES IN NOTITIAM ECCLESIÆ AFRICANÆ.`;
as notas seguintes começam99. O aviso editorial sobre61–90 deslocados permanece
como prova da convenção; não se inventa61 para fechar a Notitia60.

O construtor `pl-section-map-v3` aceita `target.section_end`, uma prova visual do
título seguinte, ligada ao último número solicitado e ao último arquivo editorial
do perfil. Exige citação única, hash da imagem, hash original do OCR e igualdade
com `bounds.end_quote`. O início da janela deve ser um marcador conferido. Um
marcador N+1 apoiado dentro da região contradiz esse fechamento e bloqueia a janela.

| Janela nova | Arquivos físicos | Ocorrências antes sem janela |
|---|---|---:|
| Admonitio64 |138–139|16|
| Notitia60 |142|76|

A janela inclui a continuação no último arquivo, mas exclui o título seguinte na
evidência regional. Em `map.json`, a prova conserva seus spans em caracteres do
XML bruto; `end_boundary_number` é nulo e a base é
`reviewed_marker_and_section_end`. Não é uma localização exata por parágrafo.

Resultado atual: **14 janelas** delimitadas, **872/5.540 ocorrências** com alguma
janela (antes780). Todas as **860 ocorrências55–64** agora possuem ao menos uma
ramificação delimitada, mas continuam ambíguas;390 têm duas ramificações delimitadas.
As12 ocorrências54 mantêm seu estado candidato. A outra ramificação ainda incompleta
não pode ser descartada só porque uma delas foi localizada.

`comparison.json` confronta os mesmos5.540 IDs e fontes: **92 ganhos, zero perdas**,
zero ocorrências acrescentadas/removidas e zero fontes divergentes. O comparador
exclui fontes ou proprietários alterados da contagem de ganho. As demais janelas e
os estados de ambiguidade permanecem preservados. Esses ganhos não são novas
resoluções semânticas nem podem ser somados aos totais globais como vínculos confirmados.

Após correções de OCR, o limite é reencontrado por literal único e registra
`ocr_changed`; literal ausente, repetido ou imagem alterada exige revisão. O script
nunca escolhe automaticamente outro título nem estende a janela até o fim do arquivo.

## Próximo ganho mecânico

- Recuperar grupos já presentes no OCR566 e preservar a fronteira interna592.
- Aplicar limites finais explícitos a outras séries, somente após localizar e
  conferir a transição editorial; não usar o fim do piloto como evidência de encerramento.
- Expandir o segmento das notas até90 com âncoras específicas do aparato. As citações
  menores dentro das notas não podem se tornar marcadores por formar uma sequência.
- Para55–64, usar o contexto editorial/temático do verbete para testar as alternativas,
  conservando ambas enquanto não houver evidência suficiente. Embedding/Jev podem
  ordenar a revisão posterior; não substituir a convenção editorial documentada.
- Tratar Sidonius592 em outro perfil. O mesmo arquivo físico não implica o mesmo
  namespace da entrada que está acima do título.
