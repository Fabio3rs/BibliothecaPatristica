# Revisão offline do piloto literal com GPT-5.4

Revisão em 2026-11-04 de `data/index_reextraction/literal20_gpt54_001`.
Modelo solicitado e retornado: `gpt-5.4-2026-03-05`; respostas bem-sucedidas
retornaram `service_tier: flex`. OCR + imagem integral, sem vizinhos ou recortes,
reasoning medium, prompt/schema literal-v1.1. Nenhuma inferência nova ou escrita
no SQLite foi realizada durante esta revisão.

## Execução e comparação

As 20 tarefas produziram JSON válido e foram salvas. As 26 chamadas incluem
seis HTTP 429 com `code: flex_unavailable`, seguidas de retry. Os seis erros
informam indisponibilidade de recursos Flex, com `retry_after: 300`; não são
falhas do schema ou respostas truncadas. Não houve fallback para serviço normal.
`completed_attempts` conta tentativas, inclusive essas falhas, e não páginas.

| Medida | Mini, literal20_001 | GPT-5.4 |
|---|---:|---:|
| Páginas | 20 | 20 |
| Entradas, incluindo filhos | 2.190 | 2.075 |
| Grupos de referências preenchidos | 1.716 | 2.033 |
| Entradas com text vazio | 132 | 0 |
| Alertas pendentes | 3.282 | 1.787 |
| Tokens de entrada | 218.674 | 222.334 |
| Tokens de saída, incluindo raciocínio | 424.057 | 302.244 |
| Tokens de raciocínio | 307.305 | 178.327 |
| Custo estimado | US$ 1,036131 | US$ 2,5447475 |

Custos são estimativas locais, não valores cobrados retornados pelo provedor.
O mini de `literal20_001` usava o prompt anterior: a comparação de 20 páginas
mistura efeito do modelo e do esclarecimento dos campos. Apenas PG148/739 e
PG113/655 têm retestes do mini com o mesmo prompt/schema v1.1; hashes foram
conferidos. Os hashes OCR/imagem coincidem entre os dois pilotos nas 20 páginas.

Menos alertas ou mais campos preenchidos não demonstram maior precisão. Os
alertas podem se repetir para texto, nome e referências do mesmo item. Os novos
2.033 grupos ainda não são 2.033 referências materiais independentes.

## Inspeção visual das duas maiores quedas de contagem

Foram abertas as imagens integrais `teste/PG113/images/PG113-655.png` e
`teste/PG127/images/PG127-750.png`, comparando exemplos com as respostas salvas.
Esta foi uma inspeção dirigida de estrutura, não uma transcrição certificada
nem avaliação visual completa das 20 páginas.

### PG113/655: 152 → 69 entradas

O GPT-5.4 reúne parágrafos longos sob lemas como `Attilas`, `Bajanus`, `Barbari`
e `Bellum`. O mini separava numerosas frases desses parágrafos em entradas.
O fac-símile sustenta o agrupamento de diversas dessas frases: por exemplo, o
parágrafo de `Attilas` contém sucessivas descrições e referências de 34 a 72.
Essas descrições permanecem em `text` na nova resposta, mas sem filhos
estruturados. Portanto a queda de contagem não equivale à perda de 83 verbetes.
A atribuição de cada subdescrição a seu localizador ainda precisa ser reconstruída.

O alinhamento OCR caiu de 97,68% no mini v1.1 para 78,59% no GPT-5.4. Isso também
não prova omissão: o grande texto de `Attilas` está presente na resposta, mas
ficou entre os trechos sem alinhamento. O alinhador de entradas inteiras não
tolera necessariamente todas as divergências de um parágrafo desse tamanho.

### PG127/750: 124 → 29 entradas

A página contém texto bilíngue acima de uma divisória e, abaixo, o título
`INDEX IN NICEPHORUM BRYENNIUM`. O GPT-5.4 começa por esse índice e omite a região
superior sem um registro explícito de ownership. A nota impressa sobre os
`numeros grandiores textui insertos` foi preservada; não autoriza converter
automaticamente os números em paginação Migne.

O verbete `Alexius juvenis...` começa na coluna esquerda e continua na direita.
A nova resposta mantém essa continuidade em um único `text`, até a referência
final `7.`. O mini dividia numerosas subdescrições. O fac-símile sustenta a
continuidade entre colunas, mas a estrutura interna permanece achatada.
O alinhamento de 47,29% mistura regiões não extraídas e falhas de correspondência
de verbetes longos; não deve ser relatado como 52,71% de conteúdo omitido.

## Gargalo demonstrado: referências descontínuas

Há **233 alertas `reference_group_not_literal_in_entry`** no novo piloto.
Em exemplos conferidos, o modelo recolhe números separados por prosa e os
concatena: `Attilas` tem `references_raw: "34. 40. 44. 48. ..."`, enquanto
`text` conserva as descrições entre esses números. A sequência não ocorre como
substring contínua no OCR ou no próprio verbete, e o validador corretamente
recusa tratá-la como uma citação contínua.

Não se deve aprovar todos esses alertas em bloco. Alguns podem conter mudanças
de leitura, números ausentes, qualificadores perdidos ou associação indevida.
O pós-processamento deve usar o `text` integral e produzir ocorrências
individuais, ordenadas, com spans próprios, preservando repetições e notação.
`references_raw` pode servir de checagem, não de origem exclusiva para atribuição.

Outros alertas: 795 alinhamentos não literais, 356 itens/campos não encontrados,
226 ambíguos, 123 incertezas declaradas pelo modelo, 20 resíduos OCR, 14 textos
numéricos sem grupo, 11 continuações, 7 conflitos de ordem/sobreposição e 2
tabelas sem verificação visual. São eventos de revisão, não verbetes distintos.

## Pontos específicos restantes

- PG148/739 retorna 100 entradas e 94 grupos, contra 98/91 no mini v1.1. Ainda
  há 31 alertas de referências descontínuas e leituras visuais incertas.
- PG066/904 melhora muito no alinhamento (37,6% → 94,3%) e nos alertas
  (404 → 79), mas muda a segmentação de 174 para 198 itens. Precisa de avaliação
  editorial antes de importação.
- PG040/427 representa a concordância em duas tabelas, 60 linhas e 360 células,
  contra quatro tabelas, 173 linhas e 346 células no mini. Formatos de tabela
  diferentes não permitem concluir melhora por contagem; pares e cabeçalhos
  precisam ser comparados por posição visual.
- O alinhamento permanece baixo em PL010/462, PL010/481 e PO022/313–318. Há
  trechos longos e diferenças de leitura a separar de omissões reais.
- Todas as páginas permanecem `import_ready: false`. Não foram alteradas
  extrações anteriores, resoluções ou evidências Jev.

## Próximo trabalho mecânico

1. Ancorar verbetes longos em trechos menores e verificar ordem, unicidade,
   limites e mudanças numéricas antes de reunir seus spans.
2. Localizar nomes e ocorrências de referências dentro dos spans da própria
   entrada. Usar offsets distintos para números repetidos; não transferir
   referências entre lemas nem converter página/linha/edição por heurística geral.
3. Registrar regiões fora do índice e metadados de OCR separadamente, sem
   confundir exclusão editorial com falta de transcrição.
4. Revisar hierarquias e pares da concordância. Só depois decidir quais trechos
   realmente precisam de nova inferência, aproveitando todas as respostas salvas.

Não se recomenda repetir o piloto inteiro para reduzir alertas do alinhador.
Também não há evidência suficiente para declarar GPT-5.4 superior em todas as
páginas ou atribuir precisão/recall ao conjunto.

A implementação posterior desses primeiros passos mecânicos e os resultados
estão em [alphabetical_literal_reconciliation.md](../../../indices/extracao/alphabetical_literal_reconciliation.md).

## Artefatos reproduzíveis

- `data/index_reextraction/literal20_gpt54_review_001/audit.py`
- `data/index_reextraction/literal20_gpt54_review_001/diagnosis.json`
- `data/index_reextraction/literal20_gpt54_review_001/pages.csv`

Executar, da raiz:

```bash
.venv/bin/python data/index_reextraction/literal20_gpt54_review_001/audit.py
```

O script só lê respostas/fontes e grava o relatório nessa pasta; não abre SQLite
nem faz HTTP. Foi executado com sucesso: 20 páginas, todas com fontes conferidas.
Não houve alteração de código de produção ou necessidade de nova suíte de inferência.
