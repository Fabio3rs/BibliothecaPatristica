# Marcadores numéricos e recuperação de índices pelas notas

Revisão posterior: [correções, próximos alvos e reexecução após corrigir OCR](index_link_next_steps_review.md).
As contagens abaixo descrevem a execução 002; a revisão documenta a versão v2 e a execução 003.

Experimento de 2026-11-06. Primeiro alvo da ordem de trabalho em
[index_link_roi_investigation.md](index_link_roi_investigation.md).
Nenhuma alteração em OCR, bancos de origem ou resolvedores de produção.

## Implementação

`scripts/experiment_footer_index_links.py` reutiliza o inventário e as ocorrências
do survey, o leitor de blocos OCR, as citações bíblicas persistidas e o algoritmo
de apoio por sequência. O código fica em `tools/indexing/footer_marker_experiment.py`.

Antes de reconstruir as séries, classifica cada ocorrência numérica:

- Localizador bíblico, chamada de nota ou número de aparato: não sustenta paginação.
- Conteúdo de nota sem interpretação segura: permanece em revisão, fora do mapa proposto.
- Número isolado: pode sustentar uma série mesmo se o XML o chamar de `rodape`.
- Cabeçalho: candidato numérico; ainda sem certificação do namespace editorial.

Números entre colchetes e números simples recebem apoio de sequência separado.
Isso **não identifica automaticamente edições ou fascículos**; o rastreio continua
sem namespace confirmado. O snapshot anterior e todas as evidências permanecem
intactos. A classificação não foi incorporada ao resolvedor geral.

As citações só são usadas quando o hash atual corresponde ao hash registrado,
o bloco do parser bíblico alinha de maneira exata e única com o bloco OCR e a
citação coincide com seu span. Há mapa de caracteres para XML, entidades e NFC;
alinhamentos ambíguos são recusados. Não são usadas coordenadas de imagem.

Em paralelo, o script guarda integralmente os blocos `rodape`, `nota`,
`nota_marginal` e `aparato_critico` que contêm palavras pesquisáveis. Cada linha
contém caminho físico, hash, tipo, span XML, conteúdo original e texto visível.
**A unidade ainda é o bloco OCR, não cada nota impressa individual.**

SQLite FTS5/BM25 compara termos do proprietário do grupo de referências com esses
blocos, dentro do mesmo volume. As consultas são amostradas com seed fixa entre
grupos atuais sem candidato na numeração do survey original. Páginas de origem
dos grupos são excluídas; essa lista pode estar incompleta. O resultado conserva
até 20 arquivos distintos, o melhor bloco de cada arquivo, termos compartilhados
e snippet centrado nas coincidências. O score BM25 não é probabilidade nem
verificação semântica. Não há lematização, expansão por sinônimos ou inferência.

## Execução e artefatos

```bash
python scripts/experiment_footer_index_links.py \
  --volume PL112 --volume PL104 --volume PG106 --volume PL206 \
  --volume PG004 --volume PO022 --volume PG148 \
  --workers 7 --query-limit 100 --top-k 20 --seed 73 \
  --out data/index_entry_parser/footer_links_003
```

Use um diretório novo. `--workers 20` é aceito, mas esta campanha tem só sete
volumes. `--query-limit` limita consultas por volume, não a leitura das notas.
`--query-limit 0` permite avaliar apenas marcadores e preparar o banco das notas.
O script não chama API, Ollama, Codex ou Jev.

Os resultados desta campanha foram gravados localmente em `data/index_entry_parser/footer_links_002/`.
Por volume: `markers.jsonl`, `candidate_diff.jsonl`, `note_matches.jsonl`,
`input_hashes.json`, `summary.json` e `notes.sqlite` em WAL. O banco é exclusivo do
experimento, com tabelas `notes`, `queries`, `metadata` e índice `note_search`.
Configuração, versão e hash da implementação ficam em `config.json`.

## Medição nos sete volumes

| Medida | Quantidade |
|---|---:|
| Arquivos OCR atuais lidos | 5.219 |
| Blocos de notas pesquisáveis | 7.277 |
| Ocorrências do rastreio numérico comparadas | 9.071 |
| Ocorrências com conjunto candidato alterado | 1.697 |
| Alternativas retiradas no mapa proposto | 9.758 |
| Retiradas com classificação mecânica não paginal | 7.406 |
| Retiradas por evidência incerta/desatualizada | 2.125 |
| Retiradas por perda de apoio de sequência | 227 |
| Ocorrências antes com candidatos, agora sem candidatos | 758 |
| Destas, antes com candidato único | 261 |

Esses números não equivalem a erros corrigidos nem a destinos certificados.
As 227 perdas indiretas de sequência são uma fila importante para revisar antes
de adotar as novas séries. Foram ignorados 95 grupos bíblicos cujo hash registrado
não corresponde ao OCR atual. Nenhum arquivo do inventário teve hash divergente.

Controles preservados após reconstruir as séries:

- PG004/234: 455 e 456 continuam apoiados apesar da tag `rodape`.
- PL206/26: 31 e 32 bíblicos deixam de sustentar paginação; os cabeçalhos legítimos
  conservam ambos os números e o arquivo candidato.

Os detalhes estão em `regression_controls.json`. Os nove fac-símiles da
investigação anterior também são regressões locais do classificador.

## O que as notas acrescentaram

Dos 1.133 grupos sem candidato numérico disponíveis, foram amostrados 557;
349 tiveram alguma coincidência lexical e 94 tiveram ao menos um candidato com
duas palavras compartilhadas. Isso **não é recall**: a amostra não tem destinos
ouro completos. PO022 não tinha ocorrências elegíveis nesta camada genérica;
seus perfis documentados não foram modificados.

Conferência dirigida em três fac-símiles, registrada em `visual_review.json`:

1. **Jesse, episcopus Ambianensis…** — índice PL104/673, referência 312.
   A busca retornou **PL104/160 em primeiro lugar**. O fac-símile contém a
   discussão da deposição de Jesse por Ebbo em **BALUZII NOTAE**, na coluna 312.
   O OCR do cabeçalho registra 319, explicando a falha de localização pela
   numeração. A correspondência visual foi preservada como evidência separada;
   não houve mudança de fonte nem promoção no banco.
2. **Gesta synodalia…** — também no índice PL104/673. A busca retornou
   **PL104/117 em primeiro lugar**. A nota `a Gesta synodalia` explica que cenas
   dos concílios eram pintadas para conservar sua memória e a derrota do erro,
   correspondendo ao assunto do verbete. O destino traz colunas 225–226, enquanto
   o snapshot do índice registra 423. A leitura numérica da origem permanece em
   revisão; a correspondência temática não autoriza resolver silenciosamente
   essa divergência.

Há, portanto, pelo menos um caso conferido em que o conteúdo das notas recupera
um destino perdido pelo OCR da numeração. Não há evidência de que certos tópicos
apareçam **sempre** nos índices. Algumas buscas retornam apenas palavras gerais
ou coincidências entre línguas, como latim `tres` e francês `très`.

## Próximas etapas

1. Auditar uma amostra independente das retiradas e das 227 perdas de sequência;
   os controles dirigidos não medem precisão global.
2. Separar notas individuais e seus lemas introdutórios quando houver gramática
   comprovada (`a Gesta synodalia`, por exemplo), preservando resíduos e spans.
   Comparar índices que explicitamente incluem notas com os demais, por seção.
3. Manter a ordem já proposta: verificar origem/material bíblico em PO022 e,
   em seguida, trabalhar no mapa interno latino delimitado de PG109. As notas
   fornecem candidatos complementares para revisão, sem substituir os mapas.

Validação local: 25 testes passaram nos módulos de marcadores, survey,
comparação bíblica e auditoria de cabeçalhos. Nenhuma inferência paga.
