# Próximas ações: código e inferência — 2026-11-03

Avaliação baseada no SQLite atual, nas respostas pagas do piloto v2 e na auditoria
`data/index_reextraction/pilot_v2_remaining11_audit_002`. Os contratos do skill
`alphabetical-index-extractor` foram consultados como especificação editorial;
nenhum agente/CLI de inferência foi executado.

Contagens reproduzidas e preparação de fontes:
`data/index_reextraction/next_analysis_plan_001/assessment.json`.
Esta etapa é uma avaliação e preparação: **zero reparos aplicados, zero chamadas
pagas, zero alterações no SQLite**. As correções propostas abaixo ainda precisam
ser implementadas e testadas; não são novas resoluções aprovadas.

## Código antes de nova leitura das páginas já pagas

| Caso | Evidência atual | Trabalho mecânico possível |
|---|---|---|
| PG110/664 | 182 referências page-line sem ambos os campos; 170 são pares numéricos simples, como `518, 2` | Preencher campos apenas com literal ancorado e convenção página/linha explicitamente documentada na seção. Preservar `ref_raw`, escopo e anotação da derivação. |
| PG110/660 e 662 | 3 + 119 referências com linha preenchida e tipo incompatível | Corrigir o tipo quando os eixos e valores já estão explícitos e comprovados. Isso não resolve automaticamente a classificação de Leo como edição/série. |
| PG148/739 | Uma duplicação integral de referência em Chumnus, com mesmo dono e evidência | Deduplicar o objeto idêntico, preservando anotação; não deduplicar apenas pelo número ou por igualdade do nome. |
| PG110/660 | Título do glossário é simultaneamente seção e exclusão | Detectar exatamente o conflito e preparar proposta de precedência; a função editorial do trecho precisa estar comprovada. |
| PL010/462 | `ibid.` recebe tomo II sem vínculo de herança comprovado | Representar a cadeia de herança local e verificar antecedente único. Não propagar o tomo para toda a página. |
| PG113/644 e 651 | Estrutura passa, mas há âncoras ambíguas e resíduos | Restringir alinhamento por vizinhos e ordem de leitura comprovada; casos não únicos continuam pendentes. |
| PG040/427 | Listas agregadas e namespace herdado sem declaração vinculada | Separar ocorrências apenas após confirmar a gramática local e vincular declarações à seção correta. Não converter Antuérpia em Migne. |

Os três primeiros grupos somam **293 ocorrências candidatas a reparo local**:
170 + 122 + 1. Não são 293 resoluções garantidas: outra validação pode continuar
falhando, e a página de destino ainda não foi localizada por essa operação.

As 12 referências restantes de PG110/664 têm formatos como `905, 16, 23`.
Não se deve preencher um único par descartando a terceira componente. O parser
precisa representar múltiplas linhas ou múltiplas ocorrências sob a regra local,
preservando o literal. Esse trabalho pode ser mecânico depois de demonstrar a
convenção; uma regex global não basta.

## O que exige leitura visual dirigida

- PL010/481 e PG148/736: conferir onde termina o lema pai e onde começa o
  sublema antes de redistribuir a referência que ambos reivindicam.
- PL010/489: confirmar título e fronteiras da seção; o título `I` não possui
  âncora única. Contexto de páginas adjacentes pode resolver parte disso.
- PG040/427: conferir alinhamento das células e números incertos da concordância.
  Citações isoladas repetidas como `10.` não comprovam o pareamento de uma tabela.
- PG113/653: revisar somente as dúvidas registradas em Romani, Sabartæasphali
  e Phrygia Minor. A imagem inteira já foi processada; repetir tudo não é a
  primeira escolha.

Esses casos podem ser resolvidos por inspeção humana ou por inferência multimodal
dirigida; não são motivos para rerodar o piloto inteiro.

### Limitação real do modo de fragmentos

`--fragment-request` existe, mas não é ainda uma ferramenta completa de revisão
dirigida no DTO v2. O preparador filtra o OCR, porém mantém a imagem integral e o
prompt genérico de extração da página principal. A pergunta específica de reparo
não acompanha a chamada. Além disso, a conversão v2 emite continuações abertas,
sem confirmação recíproca do outro fragmento.

Antes de recomendar esse comando, implementar: pedido curto de revisão com
escopo explícito; evidências e alternativas em conflito; resposta restrita aos
campos sob revisão; validação e montagem de continuações; reprocessamento local
sem sobrescrever a resposta original. Se houver recorte adaptativo, usar geometria
obtida da imagem e validada; `bbox` do OCR gerado por LLM não é confiável.

## Nova inferência útil: oito páginas ainda não extraídas como principais

Os payloads foram preparados com sucesso, incluindo fac-símiles. São quatro lotes
de duas tarefas principais; contexto não conta como tarefa principal adicional.
Não foram feitos testes de leitura/precisão dessas páginas nem chamadas reais.

| Volume | Páginas físicas principais | Objetivo | Imagens preparadas, contando recortes/contexto |
|---|---|---|---:|
| PG066 | 903, 904 | Recuperar transição entre índice analítico e autores, além dos limites incorretos do DB | 8 |
| PG127 | 750, 753 | Reconstruir origem e separar seções; 753 declara números maiores inseridos no texto | 8 |
| PO022 | 313, 318 | Ler a regra de paginação entre colchetes, notação de linhas e seções siríaca/grega | 6 |
| PG113 | 655, 660 | Examinar material de índice além do limite cadastrado em 654 | 7 |

Foi verificado no OCR que **PG066/905 já é ORDO RERUM**, assim como 906. Não é
necessário gastar uma tarefa principal para reconhecer esse título explícito;
905 já pode acompanhar 904 como contexto. PG113/666 também é ORDO RERUM.
O título detectável não certifica sozinho todos os limites internos da página.

Executar primeiro PG066 e examinar o resultado; os outros lotes são independentes
e podem fornecer evidência enquanto os reparos locais são implementados. Ainda
podem terminar bloqueados pelo validador. Não ampliar para as 102 páginas dos
quatro volumes maiores antes de estabilizar o pós-processamento.

Comandos Bash, usando `LLM_API_KEY` ou `OPENAI_API_KEY` já exportada:

```bash
extrair_amostra() {
  python scripts/reextract_alphabetical_multimodal.py \
    --volume "$1" --page "$2" --page "$3" \
    --provider openai --base-url https://api.openai.com/v1 \
    --model gpt-5.4-mini --service-tier flex --reasoning-effort medium \
    --image-detail original --mode ocr-image-crops \
    --limit 2 --workers 2 --max-cost-usd 2 --max-seconds 7200 \
    --dry-run --verbose --out "data/index_reextraction/next_${1}_001"
}

extrair_amostra PG066 903 904
# Examinar o primeiro lote antes de ampliar:
extrair_amostra PG127 750 753
extrair_amostra PO022 313 318
extrair_amostra PG113 655 660
```

O orçamento é **US$ 2 por invocação**, até US$ 8 somando as quatro, não US$ 2
para todo o conjunto. São limites, não previsão de cobrança. `--limit 2` conta
tarefas novas; retries podem acrescentar tentativas HTTP. Não é enviado limite
de tokens de saída. `--dry-run` faz inferência paga e grava staging, mas não muda
o DB; para preparação sem chamadas, acrescentar `--no-api` e usar outro `--out`.

Os previews já disponíveis ficam em
`data/index_reextraction/next_analysis_plan_001/{pg066,pg127,po022,pg113}_prepare/tasks/*/request.preview.json`.
Mostram caminhos/hashes no lugar do base64. Em inferência, o cliente materializa
as imagens com verificação de hash.

## Jev e retomada

Não rodar Jev novamente para corrigir segmentação, numeração ou origem. Reutilizar
os resultados existentes e chamá-lo posteriormente para novos pares tema–arquivo
produzidos por uma localização revisada.

Para as páginas já pagas, utilizar `audit_multimodal_reextraction.py` após reparos
de código. O fingerprint do executor inclui o código; `--resume` após modificações
pode gerar novas inferências e não substitui a auditoria offline explícita.
