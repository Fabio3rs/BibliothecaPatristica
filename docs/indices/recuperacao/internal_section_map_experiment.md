# Mapas internos por seção: piloto PG109 e continuação PG148

2026-11-06. Experimento somente leitura, sem inferência nem alteração de OCR,
bancos de origem ou resolvedores. Continuação de
[index_link_next_steps_review.md](../../historico/2026/recuperacao/index_link_next_steps_review.md).

O script `scripts/experiment_internal_section_map.py` recria candidatos a partir
do OCR atual. O perfil delimita volume, seção do índice, faixa física, números,
aviso editorial e âncoras conferidas. Não usa a posição estimada no atributo bbox.

## Convenção e fontes

PG109/582 diz: `Revocatur in hoc Indice et in duobus sequentibus Lector ad numeros
typis grandioribus, ut moris est nostri, in textu expressos.` O aviso aplica-se ao
índice e aos dois seguintes, não a qualquer índice do volume. O experimento
exige a regra da auditoria `PG109-582-595-internal_text_numbering` e os limites
físicos582–595 para consumir uma ocorrência antiga. Essas regras continuam
hipóteses editoriais delimitadas: não certificam proprietário/segmentação.

Os números grandes estão no latim paralelo; os cabeçalhos Migne e os `[P. N]`
gregos pertencem a outras séries. A edição histórica correspondente não foi
identificada, portanto o perfil não lhe atribui nome. Âncoras369@197 e472@249
vieram da investigação anterior; imagem e contexto literal são verificados.

PG148/732 diz `Revocatur Lector ad numeros grandiores textui insertos.` O caso
isolado142 usa âncoras visuais142@148 e143@149. O relato de Tralles começa no
topo de149, antes143. Não converter automaticamente o112 corrompido no OCR do
índice em142: essa revisão do literal é outra camada.

## Processamento e conservação

- Reutiliza os leitores de blocos e o mapa de caracteres XML→texto visível;
  cada número mantém caminho, hash, tipo de bloco, literal e spans no XML bruto.
- Analisa somente `texto_principal` com `script="latino"`. Classifica inícios
  de parágrafo `N.`, parênteses, `[P. N]`, quantidades e indicações explícitas
  de capítulo/data como incompatíveis com marcador interno. Os demais inteiros
  continuam **candidatos**, não números tipograficamente certificados.
- Reconstrói o apoio de sequência com `supported_sequence_nodes`, depois de
  classificar e restringir pelas âncoras. Não interpola números ausentes.
- Reutiliza `locate_number` para a janela deN atéN+1. Inclui o arquivo deN+1,
  pois a continuação deN pode estar antes do marcador nesse arquivo. Preserva
  ambiguidade, ordem invertida e limites físicos ausentes.
- Se faltaN+1, guarda o arquivo do marcadorN separadamente (`marker_file_only`),
  deixando a janela incompleta. Não o apresenta como conjunto completo.
- Conferência de fontes do índice exige hash, span e regra da seção; OCR alterado
  exige reextrair o índice. Fontes de destino são relidas; mudança de contexto de
  âncora ou de sua imagem exige revisão. Verifica os hashes novamente ao concluir.

O mecanismo não alinha automaticamente o trecho latino ao grego paralelo. O
objetivo imediato é o arquivo físico; spans do marcador não são spans do assunto.

## Resultado desta rodada

Artefatos: `data/index_entry_parser/section_maps_internal_001/`, execução final
PG109 em `run_003/`; os `run/` e `run_002/` são snapshots intermediários.

| Unidade | Resultado |
|---|---:|
| Arquivos de destino lidos | 53 |
| Números369–472 examinados | 104 |
| Números com marcador apoiado | 97 |
| Arquivos distintos contendo esses marcadores | 50 |
| Números com janela completaN..N+1 | 93 |
| Números com limite ausente | 11 |
| Ocorrências do índice na população | 523 |
| Ocorrências com janela candidata completa | 454 |
| Janelas com1 /2 arquivos, por ocorrência | 226 /228 |
| Ocorrências sem janela completa | 69 |

Das454 janelas,60 não tinham candidato na busca anterior por cabeçalhos;394 têm
conjunto disjunto dos candidatos anteriores. São diferenças de interpretação de
namespace, **não394 vínculos automaticamente corrigidos**. Zero promoções.

O classificador reconheceu97 números de parágrafo no conjunto de blocos lidos,
mas não mudou os97 pares apoiados dentro da faixa369–472. A delimitação por
seção/âncoras já excluía esses números baixos. Isso não demonstra eficácia global
do classificador nem autoriza expandir a série até1200.

## Conferência visual

`visual_review.json` registra9 imagens, seus hashes e os hashes do OCR. Uma
amostra de três páginas foi sorteada antes da inspeção, seed109, população
198–248:215,212,227. Confirmados seis marcadores404/405,398/399,428/429. Essa
amostra verifica identidade do marcador, não a atribuição de todos os verbetes.

Quatro páginas dirigidas explicaram todos os sete números sem marcador OCR:

| Arquivo PG109 | Números impressos ausentes no OCR |
|---|---|
| 218 | 410,411 |
| 228 | 431 |
| 229 | 432,433 |
| 239 | 452,453 |

Os sete ficam pendentes no mapa mecânico; não foram reconstruídos no OCR nem
inseridos como âncoras. Os outros quatro limites incompletos são409,430,451 e472,
que têm marcador inicial mas não têmN+1 disponível na série delimitada.472 está
na fronteira do piloto; não concluir que473 falta no corpus inteiro.

PG148/148–149 foi revisto como teste dirigido de continuação: o resultado conserva
os dois arquivos. As notas no rodapé e o corpo requerem tratamento distinto.

O coordenador conferiu independentemente419→222–223; seu registro está em
`data/index_entry_parser/section_maps_review_001/visual_review.json`. Esse caso
não foi adicionado como âncora de construção.

## Reexecutar após correções de OCR

```bash
python scripts/experiment_internal_section_map.py \
  --profile docs/data/pg109_latin_section_map_v1.json \
  --audit data/index_entry_parser/header_target_audit_002/audit.sqlite \
  --seed 109 --sample 3 \
  --out data/index_entry_parser/section_maps_internal_after_ocr_001
```

Use sempre saída nova. Alterações fora dos contextos das âncoras são relidas
normalmente e geram hashes/spans novos. Se uma âncora mudar, o programa interrompe
em vez de aprovar silenciosamente a leitura nova. Mudanças no índice invalidam
as ocorrências antigas; forneça a auditoria regenerada depois da extração.

Para reproduzir apenas o caso de continuação PG148, substitua `--profile` por
`docs/data/pg148_internal_continuation_map_v1.json`, remova
`--audit` e escolha outra saída. O perfil cobre somente142; não representa a
seção inteira de PG148.

Saídas: `map.json`, `summary.json`, `report.md`, `config.json` com hashes da
implementação/perfil e snapshot lógico dos registros de auditoria consumidos;
`map.sqlite` emWAL, tabelas `sources`, `markers`, `numbers`, `occurrences`,
`metadata`. Não depende de IDs produzidos por LLM nem de inferência nova.

Validação local:20 testes, incluindo os do localizador reutilizado. Cobrem
classificação, spans, capítulos repetidos, ausência sem interpolação, duplicação,
imagens/âncoras alteradas, regra de seção, fonte antiga recusada, reexecução após
correção, SQLite de origem intacto e regressão de continuação PG148.

Próximo passo: ampliar o perfil por intervalos adjacentes com avisos e âncoras
conferidas, verificando trocas de obra/numeração. Recuperação dos sete marcadores
omitidos pertence à campanha OCR adiada; este experimento apenas os registra.
