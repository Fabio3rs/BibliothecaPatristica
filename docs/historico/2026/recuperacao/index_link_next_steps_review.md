# Revisão mecânica dos próximos alvos e reexecução após correções de OCR

2026-11-06. Continuação de [footer_index_links_experiment.md](footer_index_links_experiment.md).
Rodada seguinte: [mapas por seção PG109, PL058 e fascículos PO](../../../indices/recuperacao/section_numbering_map_campaign.md).
Todos os bancos de origem foram abertos somente para leitura. Nenhuma chamada de
inferência ou promoção de referências. Os resultados são propostas e filas de revisão.

## 1. Retiradas de candidatos: duas regressões corrigidas

A comparação das execuções `footer_links_002` e `footer_links_003` cobre as mesmas
9.071 ocorrências. O classificador anterior rejeitava números isolados quando o
bloco também continha a marca `Digitized by Google`. Além disso, um colchete sem
fechamento no cabeçalho de PG148 absorvia a coluna da direita para a série entre
colchetes. Ambos os comportamentos foram corrigidos em
`tools/indexing/footer_marker_experiment.py`, versão `footer-marker-experiment-v2`.

Regras novas, sem reescrever o OCR:

- Mascarar a expressão exata da marca de digitalização apenas durante a
  classificação; texto, offsets e hashes originais permanecem preservados.
- Reconhecer um par externo consecutivo de números no cabeçalho, mesmo diante
  de um colchete não fechado entre eles. Não inferir números ausentes.
- Separar números de cronologia identificados por `A. C.`, `A. M.`, `IND.` e
  `IMP.` da paginação. Não tratar toda expressão entre colchetes como página.

Resultado: **38 alternativas restauradas**, nenhuma alternativa adicional
retirada em relação à execução 002. Isso não certifica os vínculos aos verbetes.
As 227 perdas anteriores de apoio de sequência correspondiam a **31 pares
número/arquivo**, pois várias referências reutilizam cada par. Onze desses pares
voltaram ao conjunto candidato. A fila atual ainda tem 184 arestas classificadas
como perda de sequência; mudanças de categoria também afetam essa contagem.

Os sete volumes mantêm 7.277 blocos pesquisáveis de notas. As buscas lexicais
continuam em 557 grupos, com 349 contendo alguma coincidência; não houve ganho de
qualidade mensurado nessa camada nesta revisão.

### Conferência visual dirigida

- **PL112/32:** a coluna 55 é legítima, embora apareça no bloco OCR `rodape`
  junto da marca Google. A imagem também imprime 56; o código não inventa o
  marcador omitido no OCR.
- **PG148/483:** as colunas são 953–954. `1344` e `4` pertencem à cronologia;
  o colchete aberto do OCR não torna 954 uma página da série entre colchetes.
- **PG106/18:** o fac-símile imprime 17–18 no cabeçalho. Na versão OCR examinada,
  esses marcadores não estão nos blocos elegíveis. O número 18 de uma nota não
  deve ser usado para preencher essa lacuna. A perda de apoio não justifica
  aumentar indiscriminadamente a tolerância da sequência.

Esses exemplos são regressões dirigidas, não uma amostra cega de precisão.

## 2. PO022: verso e página material estão em colunas diferentes

O novo script `scripts/review_index_link_next_steps.py` recria a fila a partir do
banco atual: múltiplos vínculos materiais, com algum número igual ao verso inicial.
Ele exige uma linha com separação explícita por pontilhado antes de apontar
conflito. Se o mesmo número também aparece à direita como página, não o rejeita.

Nesta execução, os **26 casos** têm uma correspondência de linha única dentro das
páginas explicitamente examinadas, **PO022/319–320**. Em todos, um vínculo material
usa o verso à esquerda, que não consta na lista de páginas à direita. A linha não
foi encontrada no arquivo atualmente registrado como origem de cada um deles.

Isso produz propostas com IDs dos vínculos, fontes, hashes e spans das linhas.
Não certifica automaticamente o contexto do livro bíblico nem a unicidade no
volume inteiro. Nenhum vínculo foi apagado ou corrigido no banco principal.

No fac-símile de **PO022/320**, foram conferidas diretamente as quatro linhas que
ficaram fora da revisão restrita a 319:

| Registro bíblico | Texto da referência | Página à direita |
|---|---|---:|
| 8650 | Romanos VII, 14 | 75 |
| 8651 | Romanos VIII, 17 | 88 |
| 8663 | Gálatas III, 27–28 | 97 |
| 8694 | Apocalipse V, 1, 3, 5 | 60 |

O título de Romanos vem da página anterior; a continuidade precisa ser preservada.
As demais correspondências desta rodada são mecânicas, somadas às conferências
visuais já registradas na investigação anterior.

## 3. PG109: revisar o mapa compartilhado por número

O perfil reproduzível `docs/data/pg109_latin_number_probe.json` lê os arquivos
12–581, somente `texto_principal` com script latino, reutilizando `build_series`.
É deliberadamente um **probe numérico diagnóstico**: capítulos e datas ainda
podem contaminar as séries. Não é um novo resolvedor certificado.

A revisão delimita os números **369–472**, nos arquivos **197–249**. O mapa foi
reconstruído do OCR atual e depois verificado por hash:

- 104 números a revisar;
- 97 com um arquivo candidato;
- sete sem candidato;
- 50 arquivos distintos, sem divergências de hash na execução.

Esses números descrevem o mapa, não substituem as 523 ocorrências do inventário
anterior. A próxima conferência deve priorizar os números compartilhados por
muitas referências e a continuação até o próximo marcador. Os casos sem marcador
continuam pendentes; não se deve procurar capítulo de mesmo número como substituto.

## Reexecutar depois de corrigir OCR

### Marcadores, notas e citações de arquivos de destino

```bash
python scripts/experiment_footer_index_links.py \
  --volume PL112 --volume PL104 --volume PG106 --volume PL206 \
  --volume PG004 --volume PO022 --volume PG148 \
  --workers 7 --query-limit 100 --top-k 20 --seed 73 \
  --refresh-sources \
  --out data/index_entry_parser/footer_links_after_ocr_001
```

`--refresh-sources` relê arquivos alterados do inventário e reconstrói os marcadores
com offsets e hashes novos. Também reextrai mecanicamente as citações cujos hashes
ficaram desatualizados, usando o extrator bíblico existente. Salva as novas
evidências em `refreshed_sources.jsonl`; **não atualiza `scripture_citations.db`**.
Nesta revisão, foram atualizadas em staging as citações de 48 arquivos.
Sem a opção, fontes alteradas continuam explicitamente recusadas.

Essa opção **não reextrai verbetes dos índices**. Se você corrigir uma página de
índice, os grupos antigos deixam de ser usados nas consultas por hash incompatível.
Reexecute o parser e a consolidação correspondentes e forneça o novo survey via
`--survey`. O fluxo é descrito em [global_index_target_survey.md](../../../indices/catalogo/global_index_target_survey.md).
Fontes recém-adicionadas ou renomeadas também exigem renovar o inventário do survey.
Isso evita reutilizar silenciosamente spans anteriores à correção.

### Comparar execuções, revisar PO022 e reconstruir o mapa de PG109

```bash
python scripts/review_index_link_next_steps.py \
  --before data/index_entry_parser/footer_links_003 \
  --after data/index_entry_parser/footer_links_after_ocr_001 \
  --volume PO022 \
  --index-page teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-319.txt \
  --index-page teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-320.txt \
  --internal-profile docs/data/pg109_latin_number_probe.json \
  --number-range 369:472 --physical-range 197:249 \
  --out data/index_entry_parser/link_review_after_ocr_001
```

Use sempre um diretório de saída novo. `--internal-profile` reconstrói o probe a
partir do OCR atual; alternativamente, `--internal-probe arquivo.json` apenas
revisa um snapshot existente, sinalizando hashes alterados. Nessa alternativa,
marcadores recém-corrigidos ainda não aparecem até reconstruir o mapa.

Saídas: `run_changes.json`, `sequence_loss_pairs.json`,
`scripture_material_review.json`, `internal_number_review.json`,
`rebuilt_internal_probe.json` quando solicitado, configuração, resumo e relatório.
A comparação sinaliza IDs que apareceram/desapareceram entre surveys; não presume
que alterações na população representem melhora ou regressão.

Resultados utilizados nesta revisão:

- `data/index_entry_parser/footer_links_003/`;
- `data/index_entry_parser/link_next_steps_review_003/`.

Validação: **32 testes passaram**, incluindo correção de OCR seguida de reexecução,
recusa dos spans antigos do índice, atualização do mapa interno, preservação dos
bancos de origem e casos negativos em que verso e página legitimamente coincidem.
