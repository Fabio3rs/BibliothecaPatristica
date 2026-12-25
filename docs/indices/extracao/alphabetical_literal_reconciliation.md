# Reconciliação mecânica das transcrições literais

Implementada e executada em 2026-11-04, após revisão do piloto GPT-5.4. O objetivo
é recuperar proveniência verificável nas respostas já pagas. Esta etapa não
interpreta paginação, não corrige leituras visuais e não importa dados.

Uma etapa separada aproveitou esse resultado para corrigir 91 associações no
banco principal: ver [lote aplicado e critérios](alphabetical_literal_db_repairs.md).
O reconciliador descrito neste documento continua somente leitura.

## Código e execução

- CLI: `scripts/reconcile_literal_reextraction.py`.
- Implementação: `tools/indexing/multimodal/literal_reconcile.py`.
- Testes: `tests/test_literal_reconcile.py`.

```bash
python scripts/reconcile_literal_reextraction.py \
  --run data/index_reextraction/literal20_gpt54_001 \
  --out data/index_reextraction/literal20_gpt54_reconciled_004
```

Usar um diretório novo. A execução final desta revisão já está em
`data/index_reextraction/literal20_gpt54_reconciled_003/`; as pastas 001 e 002
preservam execuções intermediárias de desenvolvimento. O comando não precisa de
chave e não faz HTTP, abre SQLite, executa agente ou gera recortes de imagem.

São verificados hashes de OCR/imagens, fingerprint do checkpoint e hash da
resposta. A análise usa o DTO arquivado em `response.json`, validado pelo schema,
sem reescrever esse arquivo, `literal.json`, validações antigas ou resoluções.
Respostas inválidas ou fontes alteradas geram erro individual e saída CLI não
zero. O código e as fontes da análise ficam identificados por hashes.

## O que mudou e por quê

O alinhador anterior tenta encontrar uma entrada longa como um único trecho e
procura `references_raw` como substring contínua. Parte das respostas GPT-5.4
conserva parágrafos completos e recolhe seus números separados por descrições.
Esses dois comportamentos exigem evidências mais granulares.

1. Uma busca de tokens preserva caixa, acentos, pontuação e notação numérica.
   Ignora espaços e registra possíveis junções alfabéticas quando o OCR contém
   hífen e quebra de linha. Não junta intervalos arábicos ou romanos, nem hífens
   lexicais sem quebra. A leitura original permanece disponível em cada span;
   junção de linha não certifica automaticamente a grafia editorial.
2. Uma correspondência completa precisa ser única. Para entradas longas sem
   correspondência completa, âncoras textuais inicial e final precisam ser
   únicas e estar em ordem/distância compatíveis. Diferenças são registradas;
   somente blocos iguais, textuais e independentemente únicos recebem spans.
   Lacunas não são contabilizadas como verificadas.
3. Nome e referências são procurados apenas dentro do texto da própria entrada,
   e precisam se ligar a tokens efetivamente correspondentes no OCR. Nenhum
   número é procurado livremente no volume para preencher uma referência.
4. Além de grupos contínuos, suporta listas simples de grupos numéricos
   terminados por ponto, como `34. 40. 40.`. A atribuição das ocorrências deve
   ser única, ordenada e sem sobreposição. As duas ocorrências de `40.` recebem
   offsets diferentes. A cadeia não é expandida nem interpretada como páginas.
5. Notações como `Leo 770, 9`, `I, 757; II, 547`, subscritos, intervalos e
   `seqq./ibid.` podem ser ancoradas literalmente quando contínuas. Formas
   descontínuas mais complexas continuam pendentes; não há parser universal
   implícito nem descarte automático de qualificadores.
6. Spans sobrepostos entre entradas sinalizam ambos os possíveis proprietários.
   Eles são excluídos das contagens de evidência sem conflito; não existe regra
   de prevalência da primeira entrada.

Essas regras derivam do contrato editorial da skill
`.codex/skills/alphabetical-index-extractor/SKILL.md` e dos documentos
`contrato_interpretacao_indices.md` e `glossario_notacao_editorial_indices.md`.
A skill foi usada como especificação; nenhuma inferência por agente foi executada.

## Resultado nas 20 páginas GPT-5.4

Fontes: `literal20_gpt54_001`. Resultado final: `literal20_gpt54_reconciled_003`.

| Situação da entrada | Quantidade |
|---|---:|
| Correspondência integral com o OCR, pelas regras acima | 1.787 |
| Correspondência parcial, com diferenças registradas | 31 |
| Sem âncora segura | 253 |
| Mais de uma ocorrência completa possível | 4 |
| Total | 2.075 |

Dentro das 1.787 entradas integralmente ancoradas, **1.701** também têm os grupos
de referências ancorados, somando **1.851 segmentos literais**. Entre elas,
**85 entradas** tiveram cadeias descontínuas recuperadas. Esses números se
sobrepõem: 85 não devem ser somados a 1.701. Segmentos podem conter página/linha,
qualificadores ou múltiplos números; não são contagem canônica de páginas citadas.

| Volume | Entradas analisadas | Integrais | Parciais | Sem âncora única | Com grupos de referências ancorados integralmente |
|---|---:|---:|---:|---:|---:|
| PG110 | 390 | 304 | 0 | 86 | 272 |
| PG113 | 861 | 783 | 5 | 73 | 777 |
| PG148 | 207 | 166 | 4 | 37 | 153 |
| PL010 | 79 | 33 | 19 | 27 | 18 |
| PG066 | 338 | 326 | 0 | 12 | 322 |
| PO022 | 71 | 59 | 0 | 12 | 59 |
| PG127 | 113 | 100 | 3 | 10 | 84 |
| PG040 | 16 | 16 | 0 | 0 | 16 |

Esta tabela cobre as páginas do piloto, não todos os índices de cada volume.
Em particular, PG040 contém também a concordância em tabelas: as 16 entradas
acima não incluem nem validam as células da concordância.

Exemplos conferidos em PG127/750: as referências de `Alexii cum fratre...`
incluem várias ocorrências de `60.`, `62.`, `63.`, `64.`, `70.` e `72.`; elas
ficaram em spans distintos e ordenados. Em `Alexius Comnenus...`, a diferença
`pereat` (resposta) / `percat` (OCR) permanece explicitamente registrada. A
disponibilidade de outras referências desse parágrafo não aprova a entrada toda.

## Artefatos e leitura dos status

- `summary.json`: contagens, hashes de código e caminhos das tarefas.
- `entries.csv`: uma linha por entrada, status de âncora e referência, conflitos
  e próxima ação sugerida.
- `tasks/*/reconciliation.json`: texto/nomes/referências originais, spans,
  evidências com IDs reais de linha/bloco, normalizações e divergências.

`references_aligned` pode incluir campos dentro de entradas parcialmente
ancoradas. Para o subconjunto integral sem conflito, usar
`entries_with_anchored_reference_groups`, não o total bruto de campos alinhados.
A cobertura nova é apenas de evidências de entradas: exclui headings, notas e
tabelas, não substitui a cobertura antiga e não é recall visual.

Todos os registros mantêm `needs_editorial_review: true` e
`import_ready: false`. A correspondência literal não certifica ownership,
hierarquia, completude, número de destino ou correção do OCR. Alertas antigos
não foram apagados; o relatório oferece evidência nova para tratá-los.

## O que falta, sem repetir a inferência inteira

O CSV distribui as 2.075 entradas em ações não sobrepostas:

- **1.732:** estrutura/interpretação editorial a validar, com texto e referências
  ancorados ou sem grupo de referências declarado.
- **55:** texto ancorado, mas notação das referências ainda não reconciliada.
  Próxima frente mecânica: separar notações complexas com seus qualificadores,
  preservando série, tomo, página/linha e ocorrências.
- **31:** diferenças textuais já delimitadas. Revisar os trechos correspondentes
  no fac-símile antes de aceitar correção visual ou alterar OCR.
- **257:** falta âncora única. Inspecionar a leitura, sua extensão e a origem;
  a maior concentração está em PG110 e PG113.

A tabela Antuérpia–Oxford, limites internos de seção, hierarquia de subdescrições,
continuações entre páginas e resíduos de OCR ainda exigem etapas específicas.
Não foi feita exclusão automática de notas de OCR, watermark ou conteúdo acima
de um título. Não é necessário chamar Jev ou repetir as 20 extrações para usar
este resultado; futuras inferências devem ser limitadas às dúvidas visuais que
persistirem após a revisão mecânica.

## Verificação

**90 testes passaram**:

```bash
.venv/bin/python -m pytest -q \
  tests/test_multimodal_literal.py tests/test_multimodal_reading.py \
  tests/test_literal_reconcile.py --tb=short
```

Incluem repetição e ambiguidade numérica, ordem e sobreposição, mudança de
dígitos, subscritos, intervalos romanos/arábicos, notação editorial, diferenças
em parágrafos longos, fontes alteradas, respostas inválidas, preservação dos
artefatos e proibição de HTTP/SQLite no teste offline. Não há teste de rede a
executar nesta etapa, pois o novo caminho não usa rede.
