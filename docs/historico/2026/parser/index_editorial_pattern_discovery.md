# Descoberta mecânica de padrões editoriais e diagnóstico de fonte

Implementação: `scripts/discover_index_editorial_patterns.py`,
`tools/indexing/editorial_pattern_discovery.py` e
`tools/indexing/editorial_pattern_history.py`.

O objetivo é reconhecer famílias de notação e distinguir problemas de extração,
contexto e leitura OCR antes de investir em localização semântica. O resultado é
um inventário pesquisável por SQL e exportável, separado dos resolvedores e do
catálogo canônico. Não cria novos destinos nem corrige automaticamente leituras.

## Método

1. Lê a fila de pendências e recupera o **grupo literal completo** no inventário
   de extração. Um item `104` pode vir de `II, 104, 108`, ou de uma referência cujo
   tomo ficou no campo do proprietário. Guarda ambas as representações.
2. Tokeniza números arábicos, formas romanas, letras e subscritos, preservando
   pontuação, qualificadores, valores e offsets na referência original. Exemplos:
   `R , N LETTER .`, `N , N`, `N – N`. Uma forma romana isolada C/D também pode
   representar subdivisão por letra: o template não decide esse significado.
3. Agrupa por **volume, arquivo de origem, template e romano terminal do
   proprietário**. Não presume que todo o volume tenha uma única convenção.
   Mede repetição por grupos distintos, evitando contar interpretações alternativas
   como observações independentes. Exporta frequências e intervalos dos valores
   em cada posição. Esses intervalos não determinam a semântica dos números.
4. Lê somente as páginas-fonte selecionadas e uma vizinhança configurável. Os
   leitores XML existentes excluem atributos e mantêm os spans do corpo. Procura
   predicados de explicação associados a números/letras, com testes negativos
   para verbetes sobre o livro de Números, Numerianus e significados simbólicos.
5. Extrai associações explícitas candidatas, por exemplo romano → tomo,
   arábico → coluna, primeiro → livro, segundo → epístola. Conserva a citação,
   caminho, hash do texto e span. Declarações vizinhas são **pistas sem escopo
   confirmado**: não são propagadas a todas as referências ou através de páginas
   mistas. Títulos locais são registrados para a análise subsequente.
6. Audita a extração: fonte alterada, span incompatível, grupo ausente no
   inventário, romano terminal fora do campo da referência e múltiplas linhas
   com aparência de verbetes dentro do proprietário. Cada caso preserva sua
   evidência. Texto literal correto não demonstra atribuição correta do lema.
7. Opcionalmente consulta `ocr_versions.db` **somente em leitura**. Seleciona
   páginas por impacto, alternando volumes, e um número limitado de grupos por
   página. Compara referências apenas quando encontra flancos únicos de quatro
   tokens dos dois lados, preservando os snapshots e modelos de cada versão.
   Divergência numérica identifica leituras conflitantes; não determina qual está
   correta. Falha de alinhamento não é classificada como omissão.

Hash diferente de imagem não impede a comparação. A política de identidade
histórica existente distingue cadastro por volume/página, imagens idênticas e
exceções estruturais documentadas. Versões de material removido de PL020 não
são comparadas como se pertencessem ao mesmo conteúdo. Hash do texto é usado
para aferir a validade dos offsets, sem excluir o registro da análise.

## Execução do piloto

Saída vigente: `data/index_catalog/editorial_patterns_pilot_004/`.
As execuções `_001` a `_003` foram intermediárias e não devem ser somadas.

```bash
python scripts/discover_index_editorial_patterns.py \
  --volume PL003 --volume PL101 --volume PG122 --volume PG110 \
  --volume PG104 --volume PL217 --volume PL027 --volume PO015 \
  --neighbors 2 \
  --versions-db data/ocr_versions.db \
  --history-max-pages 8 --history-max-groups 8 \
  --out data/index_catalog/editorial_patterns_next
```

O diretório de saída deve ser novo. Sem `--volume`, examina toda a fila fornecida;
continua lendo somente as fontes dessa fila e seus vizinhos, não todos os OCRs do
corpus. O histórico permanece limitado por `--history-max-pages` e
`--history-max-groups`. Sem `--versions-db`, executa apenas o diagnóstico de padrões
no OCR atual. Não há chamadas a LLM, Codex CLI ou serviços de inferência.

Entradas padrão:

- `--pending data/index_catalog/destination_gap_audit_combined_002/items.jsonl`
- `--survey data/index_entry_parser/global_targets_20261106_004/survey.sqlite`
- `--root teste`

A fila padrão contém 62.075 interpretações pendentes do catálogo principal.
Os 60 registros do suplemento histórico não estão nessa população. O piloto
selecionou 6.875 itens, em 5.985 grupos e 164 páginas-fonte de oito volumes;
207 arquivos foram lidos incluindo os vizinhos.

| Achado do piloto | Quantidade |
| --- | ---: |
| Templates distintos | 178 |
| Padrões por página e contexto romano | 924 |
| Padrões com pelo menos três grupos distintos | 366 |
| Itens cuja forma difere do grupo literal completo | 1.433 |
| Itens com romano terminal no proprietário, fora da referência | 350 |
| Itens com múltiplas linhas de aparência independente no proprietário | 51 |
| Itens sem grupo correspondente neste inventário | 42 |
| Versões OCR examinadas em oito páginas | 39 |
| Comparações com divergência numérica / grupos distintos envolvidos | 12 / 9 |
| Novos destinos físicos | 0 |

Os 350 itens correspondem a 341 grupos; os 51 correspondem a 40 grupos.
São **suspeitas de estrutura**, não 401 erros editoriais certificados.
Os 42 casos sem grupo não foram rotulados como OCR alterado. Os demais 6.833
itens têm referência literal e span compatíveis com o arquivo atual.
A amostra de histórico é dirigida, não aleatória: não estima taxa global de erro.

### Exemplos recuperados automaticamente

- **PL101/727:** a nota define romanos I/II como tomos da edição Frobenius e
  arábicos como páginas. Isso impede interpretar automaticamente esses números
  como colunas Migne.
- **PL003/807:** romano → tomo; arábico → coluna; letra → parte da coluna.
- **PL217/585:** primeiro número → livro; segundo → epístola.
- **PG110/660:** primeiro → página da edição Petropolitana; segundo → linha
  dessa edição. A própria nota alerta que as linhas não correspondem às da edição
  presente.
- **PG104/777 e 806:** remissão a números maiores intercalados no texto latino,
  reaproveitando o reconhecedor anterior de explicações editoriais.
- **PO015/293:** remissão às páginas do fascículo marcadas entre colchetes;
  números em itálico distinguem alusões.

Os caminhos completos e spans dessas declarações estão em `notices.jsonl` e no
relatório da execução. Esta rodada conferiu o texto OCR, não renovou a revisão
visual de todas as declarações.

Exemplos de diagnóstico da extração: em PG110/651, o proprietário de `206, 293`
contém várias linhas anteriores com outros nomes e referências. Em PG122/783,
`A Saracenis vastata, I` ficou no proprietário e `711` no campo de referência.
O segundo caso prova separação do contexto entre campos, mas não prova que
um resolvedor posterior o tenha descartado.

Exemplos de versões: PG104/787 tem `369 b.` no OCR atual (gpt-5.4-mini), contra
`569 p.` em duas versões Tesseract/migne. PL101/731 tem `II, 190.` no atual
(qwen3.5:397b-cloud), contra `II, 498.` em uma versão gpt-5-mini. Os spans atuais
coincidem com a extração nesses casos: existe uma divergência de leitura anterior
à localização, não um erro demonstrado de cópia da referência pelo extrator.
Não foi escolhida uma dessas leituras como correta.

## Artefatos e repetição após correções OCR

- `patterns.sqlite`: SQLite WAL, tabelas `patterns`, `occurrences`, `notices`,
  `history_pages`, `history_checks` e `metadata` (histórico apenas quando solicitado).
- `patterns.jsonl`, `occurrences.jsonl`, `notices.jsonl`: resultados e evidências.
- `families.csv`: ranking por frequência, grupos e volumes.
- `history_audit.json`, `history_sources/`: comparações, versões/modelos e snapshots.
- `summary.json`, `manifest.json`, `report.md`: contagens, parâmetros e proveniência.

Se o OCR mudar, execute novamente em outra saída. Os spans antigos ficam
sinalizados; o script não reescreve a extração nem transfere offsets silenciosamente.
Para obter estatísticas atualizadas de pendências, regenere também a auditoria
usada como entrada. O manifesto registra o hash da fila, dos grupos selecionados,
dos arquivos consultados e das implementações centrais. Não há promoção canônica.

Validação: 52 testes nas suítes de descoberta, diagnóstico de destinos e notações.
Incluem spans literais, leituras conflitantes, dados intactos, falsos positivos
reais do piloto, listas versus intervalos e contagem por ocorrência independente.

Continuação implementada: [correções mecânicas de contexto e segmentação](../recuperacao/index_context_repairs.md).
A campanha `context_repairs_002` reaproveita esta fila para corrigir 371 registros
na busca e acrescentar 192 cláusulas com proveniência, sem novos destinos físicos.
