# PG069: novas comparações visuais e origem da consulta incompleta

Auditoria de 2026-11-05, por leitura do assistente dos fac-símiles locais,
OCR, histórico Git, payloads, SQLite em modo somente leitura e rankings
congelados. Nenhuma chamada de inferência ou alteração do banco principal.
Não constitui revisão humana independente.

Evidências estruturadas, hashes, snapshots dos registros e consultas efetivas:
`data/index_retrieval/pg069_facsimile_trace_20261105/audit.json`.

## Onde Rachel se perdeu

O fac-símile `teste/PG069/images/PG069-743.png` mostra, sob R:

> Rachel formosa
> typus Ecclesiæ ex gentibus collectæ, 123, 124, 130, 184.

A primeira linha continua a frase anterior do índice, mas `Rachel formosa`
inicia uma nova proposição que continua na linha seguinte. Não há separador
editorial entre `formosa` e `typus`.

| Etapa inspecionada | Conteúdo observado |
|---|---|
| Fac-símile | Frase contínua, distribuída em duas linhas, dentro de R. |
| OCR atual | Preserva `Rachel formosa` e a continuação no mesmo bloco. |
| OCR histórico no Git | Também preserva ambas as partes e a ordem correta R → S. |
| `intermediate_payloads/PG069/entries.json` | Já separa `0809 = Rachel formosa` e `0810 = typus Ecclesiæ…`. |
| Payload alfabético final | Mesma divisão; as quatro referências pertencem apenas a 0810. |
| SQLite | Conserva os dois registros; `context_raw` é nulo em ambos. |
| Manifesto do benchmark | `query` é literalmente o `lemma_raw` de 0810. |
| Texto enviado ao embedding | `Query: typus Ecclesiæ ex gentibus collectæ`, sem Rachel. |

O código `load_labels` em `tools/indexing/semantic_retrieval_experiment.py`
atribui `query = lemma_raw`. `evaluate` adiciona a instrução ao mesmo texto;
só cria variantes contextuais quando `context_raw` está preenchido. Não há
remoção de `Rachel` nessa etapa. O importador em
`scripts/import_alphabetical_index_json.py` grava os campos recebidos no payload.
Foram comparados oito registros entre intermediário, payload e SQLite: os
campos de lema, texto, contexto e agrupamento são iguais nas três camadas.

**Conclusão confirmada:** a perda já existia na extração/estruturação histórica
dos verbetes, antes do banco e dos embeddings. Não é perda de caracteres na
transcrição OCR observada. O padrão é compatível com tratar uma quebra de
linha como fim de entrada, mas o código exato executado originalmente não foi
recuperado. Não é possível atribuir essa operação especificamente a uma LLM,
a um parser ou à leitura direta do fac-símile.

Os logs originais `data/alphabetical_index_logs/PG069/stdout.log` e `stream.log`,
referidos no registro de falha, não estão presentes. Há logs de descoberta
posteriores; eles não demonstram como foram gerados os verbetes antigos.
O reparador `repair_pg069_hyphen_artifacts.py` registra junções condicionadas
a hífen terminal. `Rachel formosa` não termina em hífen: essa regra não une
0809 a 0810. Não executar esse reparador como solução geral de continuação.

### Verificação do OCR histórico

O snapshot guardado é de 2026-09-04 e tem SHA256
`d07bc514e1d718138b24e2562497f2925f5848cd06a5ea940308ddd6e97b6915`
para o arquivo físico 743. Esse conteúdo foi recuperado exatamente no commit
`ad60a8378b4`. O OCR atual tem hash diferente, correspondente a `35a2495334d`.
Ambos preservam a frase. A versão anterior `4c54077afa4`, de julho, também
preserva a frase e o agrupamento R. O payload informa geração em 2026-07-25;
essa data é metadado do artefato, não prova de qual revisão foi lida na execução.

### Confirmação em `data/ocr_versions.db` (somente leitura)

Por indicação do usuário, foi consultado o histórico de 740 e 743 usando URI
SQLite `mode=ro` e `PRAGMA query_only=ON`. Nenhuma migração, checkpoint ou
escrita foi executada. O extrato auditável está em `ocr_version_history.json`
no diretório desta auditoria; todos os hashes de texto consultados foram
recalculados e conferidos.

Para a página 743, três versões preservam literalmente a frase completa:

| ID em `ocr_results` | Data registrada | Motor/modelo registrado | Correspondência |
|---|---|---|---|
| 942131 | 2026-07-21 | Ollama / `qwen3.5:397b-cloud` | Hash `cc2fc51…`, igual ao OCR de julho recuperado do Git. |
| 1160456 | 2026-08-27 | OpenAI / `gpt-5.6-luna` | Hash `d07bc514…`, igual ao snapshot histórico. |
| 1256563 | 2026-09-14 | OpenAI / `gpt-5.4-mini` | Hash `31aca5eb…`, igual ao arquivo atual; `is_current=1`. |

Esses nomes e datas são os metadados locais do banco. A versão de julho
precede a data de geração declarada no payload e já contém `Rachel formosa`
seguido da continuação; isso reforça a identificação do problema na
segmentação estruturada. Ainda não há vínculo de execução que prove qual
`ocr_results.id` o extrator alfabético efetivamente leu.

Versões anteriores apresentam erros de transcrição, como `formatur`,
`genibus` ou números `125, 134, 150`; mesmo nessas amostras Rachel permanece
ligada ao assunto. A ausência de correspondência literal no JSON do histórico
não significa ausência do personagem: os trechos variantes foram preservados
separadamente. Portanto, há defeitos de OCR em versões antigas, mas eles não
explicam a separação observada de `Rachel formosa` em um registro sem referências.

## Comparações adicionais com o fac-símile

| Caso | Conferência | Resultado |
|---|---|---|
| Rachel formosa | Índice físico 743 | Uma frase foi dividida em 0809/0810. Ambas ficaram sob S, embora o impresso esteja sob R. |
| `Data Racheli qui significet, 137.` | Índice físico 743, verbete Mandragora | Separado em 0651 (`Data Racheli qui`) e 0652 (`significet, 137.`). Repete a divisão na quebra de linha; perde também o antecedente Mandragora. |
| `Pacis et concordiæ commendatio, 160.` | Índice 743; corpo 144, 145 e antigo destino 96 | Marcador interno 160 em 144 e 161 em 145. O texto trata de paz e reconciliação entre Jacó e Esaú. O arquivo 96 tem cabeçalho 160, mas marcadores internos 97/98. |
| `Rachel in partu Benjamin est mortua, 138.` | Índice 743 e corpo 128 | Entre 138 e 139 aparece `Obiit enim Rachel in ipso partu Benjamin`. Texto da entrada foi reunido pelo reparo de hífen, mas ficou no grupo J, em vez de R. |
| `Rachel quid interpretetur, 129.` | Índice 743 e corpo 120–121 | Marcador 129 no fim de 120, 130 em 121. A definição `ovis Dei: hoc enim interpretatur Rachel` está em 120 **antes** de 129. Exige cuidado com contexto e precisão da citação; não promover span exato automaticamente. A entrada está sob T no payload. |
| `Rebecca figura est Ecclesiæ … 111.` | Índice 743 e corpo 106–107 | Marcador 111 no fim de 106, continuação em 107. A formulação explícita `Ecclesia, cujus est typus Rebecca` aparece **depois** de 112 em 107. A vizinhança é pertinente, mas não prova que essa frase esteja dentro de 111. As outras referências 91/92/96 não foram auditadas aqui. |

As duas últimas comparações mostram por que uma referência impressa não deve
ser automaticamente declarada errada se a formulação esperada estiver logo
fora do intervalo: pode haver contexto anterior/posterior ou imprecisão
editorial. Preservar a citação e a observação dos marcadores separadamente.

## Pax: a busca já recuperava a região correta

Resultados existentes de `xml_context_volume_001`, chunks/instruct, contra
745 páginas elegíveis, sem nova inferência:

| Arquivo físico | Rank | Significado na auditoria |
|---|---:|---|
| 144 | 1 | Início do intervalo interno 160 e discussão da paz. |
| 145 | 7 | Continuação da discussão, antes do marcador 161. |
| 96 | 201 | Antigo gabarito, baseado no cabeçalho 160; contém também uma menção à paz, mas em outro intervalo editorial. |

O gabarito fazia o benchmark contabilizar como falha uma recuperação pertinente
à referência de Pax. Isso corrige a interpretação dessa consulta; não estabelece
precisão geral do modelo nem autoriza recalibrar métricas com novos rótulos
sem registrar a revisão e o critério de cobertura dos intervalos.

Os três registros resolvidos inspecionados (818704, 818732 e 818733) guardam
`resolver: exact_header`, depois evidência `bracketed_header_sequence` e
validação temática positiva por Jev, com `numbering_scope: null` e
`visual_check: null`. A sequência de cabeçalhos foi validada, mas não a
identidade entre essa numeração e a declarada pelo índice. É uma falha
distinta da segmentação do lema.

## Encaminhamento

1. Corrigir a segmentação no staging com spans de origem e revisão das letras,
   preservando os registros originais e as referências por ocorrência.
2. Reconstruir o contexto apenas a partir do índice: não acrescentar personagens
   inferidos das páginas de destino e não concatenar todo par de entradas vizinhas.
3. Reutilizar o auditor de sequências internas e a lógica de continuidades;
   declarar o sistema de numeração por seção antes de validar destinos.
4. Preparar um novo manifesto experimental revisado, mantendo os manifestos
   antigos como histórico. Os achados desta auditoria ainda não foram aplicados
   ao banco ou ao gabarito congelado.

Não foi necessário executar a suíte de testes: esta entrega acrescenta apenas
evidências e documentação. Foram executadas verificações locais de igualdade
dos oito registros entre etapas, hashes dos arquivos e consulta efetivamente
enviada ao modelo.
