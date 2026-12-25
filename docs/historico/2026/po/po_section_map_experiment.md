# Mapas experimentais por fascículo da Patrologia Orientalis

2026-11-06. Implementação offline em
`tools/indexing/po_section_map_experiment.py`, versão `po-section-map-v1`.
Nenhum banco é aberto: fontes OCR atuais e perfil documental entram; artefatos
de staging saem. Nenhum OCR, resolvedor ou referência existente é alterado.

## Convenções e limites

| Volume / obra | Fontes bíblicas físicas | Corpo de destino físico | Namespace |
|---|---|---|---|
| PO015, *Les Trophées de Damas*, XV/2 | 293–296 | 181–292 | Página entre colchetes; aviso293 explícito |
| PO016, *La Perle précieuse*, XVI/4 | 771–772 | 607–770 | Página entre colchetes, associação contextual ainda a revisar |
| PO022, *Homiliae cathedrales*, XXII/2 | 319–320 | 213–312 | Página entre colchetes; aviso313 vale para as tabelas seguintes |

São páginas inteiras de índice bíblico. As seções seguintes começam em297
(nomes próprios),773 (sumário) e321 (citações patrísticas), respectivamente.
O perfil conserva aberturas, cabeçalhos finais, próxima seção, folha de rosto
e aviso/sumário com caminho, SHA256 e citação literal única. O sumário PO016/774
e PO022/322 foi conferido novamente no fac-símile. PO016 continua sem aviso
explícito equivalente: apoio contextual não vira confirmação editorial.

O corpo de PO022 reutiliza exatamente o perfil
`data/index_entry_parser/profiles/po022_bracketed_pilot.json` (213–312).
O aviso313 permite estudar adicionalmente o índice IV de319–320. O experimento
reutiliza `build_header_series` e `locate_header`, de
`tools/indexing/parser_target_experiment.py`, sem duplicar o resolvedor.

## Extração e vínculo mecânicos

Somente números literais entre colchetes em cabeçalhos entram na série,
que ainda precisa de apoio sequencial. Números de corpo, notas ou paginação
contínua não substituem os marcadores ausentes. Não há offset inferido do
sufixo físico, interpolação de lacunas ou busca em outro fascículo.

Nas páginas de índice, o script isola as colunas pelo pontilhado:

- PO015: `82, 8 s.` significa página82, linha8 seguinte. Nunca duas páginas.
- PO016/PO022: lista de páginas ou intervalo explícito. Todos os arquivos
  correspondentes a todos os números do intervalo são preservados; faltando
  qualquer número, o resultado é parcial.
- O texto à esquerda permanece literal. Livro/capítulo herdados ainda não são
  reconstruídos. `CXVIII,46 ... 79` produz página79, jamais página46.

Ocorrências repetidas continuam distintas por SHA e span. Listas não reconhecidas
permanecem na fila de notação. Esses registros são fragmentos estruturados,
sem alegação de completude do OCR ou validação integral dos verbetes bíblicos.
O banco antigo não entra nesse casamento, evitando suas origens erradas em PO022.

## Resultado do piloto

Artefatos: `data/index_entry_parser/section_maps_po_001/`.

| Volume | Arquivos de destino lidos | Números citados distintos | Com arquivo único | Ocorrências materiais | Com mapa completo |
|---|---:|---:|---:|---:|---:|
| PO015 | 112 | 81 | 65 | 314 | 245 |
| PO016 | 164 | 96 | 93 | 193 | 186 |
| PO022 | 100 | 74 | 69 | 149 | 138 |
| Total | 376 | 251 | 227 | 656 | 569 |

Foram isoladas639 linhas pontilhadas nas oito páginas; todas couberam nas
gramáticas limitadas deste piloto. Isso não conta linhas omitidas pelo OCR,
nem linhas sem pontilhado. Há24 números citados sem marcador apoiado, afetando
87 ocorrências. Não há ambiguidades entre arquivos nos números mapeados.
As569 ocorrências completas são candidatos, não novos links certificados ou
ganho líquido sobre o DB. Os193 registros PO016 podem conter intervalos:
ocorrência não é contagem de páginas.

Conferência nova de três números sorteados com seed173, um por volume:
PO015 `[63]`→241; PO016 `[73]`→677; PO022 `[65]`→275. Os três cabeçalhos
impressos confirmam o mapa. A amostra verifica o marcador, não o conteúdo
semântico de cada referência. Os seis destinos previamente examinados
(PO01561/82, PO01633/53, PO02279/83) permanecem no mapa.

## Reexecutar após correções

```bash
python scripts/experiment_po_section_map.py \
  --profile docs/data/po_fascicle_section_maps_v1.json \
  --root teste \
  --out data/index_entry_parser/section_maps_po_after_ocr_001
```

Use saída nova. O script relê OCR de destinos **e** índices; não reutiliza os
spans antigos. Se uma fonte documental do perfil mudar, falha explicitamente:
revisar a citação/limite e atualizar o hash do perfil antes de rodar novamente.
Não renovar hashes cegamente. Quando um fac-símile está ligado à evidência do
perfil, seu hash também é validado. Duplicatas físicas são recusadas; páginas
de índice ausentes abortam. Arquivos de destino ausentes ficam contabilizados.

Saídas: `maps.jsonl`, `links.jsonl`, `notation_pending.jsonl`, `page_inventory.jsonl`,
`sources.json`, `scope_evidence.json`, `profile.json`, `config.json`,
`summary.json`, `report.md`. O piloto também conserva `visual_review.json`;
essa revisão humana não é automaticamente refeita por uma reexecução.
Cada página de destino registra spans brutos dos marcadores quando disponíveis.

Testes: `pytest -q tests/test_po_section_map_experiment.py` — oito passaram.
Cobrem página/linha, listas/intervalos, ausência de marcador, preservação de todos
os destinos de intervalo, outra numeração igual fora do fascículo, spans,
correção OCR seguida de reexecução, fonte documental alterada e arquivo duplicado.

Próximo passo: revisar os24 números sem marcador, mantendo omissões de OCR
separadas da interpretação, e ligar estes fragmentos à hierarquia bíblica já
extraída. Sem isso não promover as linhas ao banco principal.
