# Revisão offline das 11 páginas restantes — 2026-11-03

Execução examinada: `data/index_reextraction/pilot_v2_remaining11_001`.
O comando com `--resume` reaproveitou 11 respostas: **zero chamadas novas e zero custo
novo**. `tasks_exhausted` significa que não há tarefas pendentes de execução; não
significa que as extrações passaram na validação.

Auditoria final desta revisão:
`data/index_reextraction/pilot_v2_remaining11_audit_002/audit.json`.
As respostas pagas, seus checkpoints e o SQLite principal foram preservados.

## Correções mecânicas realizadas

- O alinhador agora compara números apenas do texto visível. Ao procurar uma
  frase entre blocos, números dos atributos XML `bbox` estavam sendo confundidos
  com números impressos. A checagem de referências não atribuídas recebeu a mesma
  correção. Números efetivamente presentes no OCR continuam protegidos contra
  substituição pelo fuzzy matching.
  Esses `bbox` são estimativas de LLM, não medições: nunca foram utilizados para
  gerar os recortes desta pipeline. A correção descrita é exclusivamente textual.
- Cabeçalhos tipados como `cabecalho` podem fornecer evidência para mais de uma
  seção sem receber duas posses exclusivas. Exclusões do mesmo cabeçalho são
  contabilizadas como contexto compartilhado. Conflitos no corpo permanecem erros.
- Uma seção vazia, sem título localizável nem entradas, regras ou concordâncias,
  fica registrada como pendência, sem virar seção canônica fictícia. Seções com
  conteúdo e sem evidência continuam bloqueadas.
- Leituras inteiramente idênticas, na mesma seção e sob o mesmo pai, ancoradas na
  mesma ocorrência única, são deduplicadas com anotação e evidência. Em PG113/644,
  isso removeu **36 entradas repetidas e 44 referências duplicadas** do derivado.
  Entradas distintas, ocorrências repetidas no impresso e disputas entre pai e
  sublema não são fundidas por essa regra.
- `--verbose` passa a mostrar resultados individuais também nos cache hits,
  incluindo erros e caminho do resultado. Os erros de validação passaram a citar
  os IDs locais envolvidos. Uma falha canônica já não é mascarada pelo estado
  `partial_extraction`.

Cada intervenção de conversão está em `alignment.json/mechanical_annotations`.
Nenhuma dessas regras altera a resposta original nem aprova a importação.

## Resultado por página

As contagens abaixo são objetos do **staging derivado**, não contagens verificadas
de todas as ocorrências impressas. O validador para no primeiro erro estrutural;
eliminá-lo pode revelar outros. As pendências de alinhamento também são registradas.

| Volume / arquivo físico | Entradas | Referências | Estado | Primeiro bloqueio ou pendência principal |
|---|---:|---:|---|---|
| PL010 / 462 | 13 | 39 | validation_failed | `ibid.` em ABRA herda tomo II sem uma declaração de escopo correspondente. |
| PL010 / 481 | 21 | 55 | validation_failed | A mesma ocorrência `I, 619` foi atribuída a e5 e e6; a resposta também trata I como edição, exigindo revisão de tomo/edição. |
| PL010 / 489 | 28 | 121 | validation_failed | A seção s1 não tem evidência única para o título proposto `I`. Há numerosas âncoras ambíguas. |
| PG148 / 736 | 107 | 216 | validation_failed | A referência 14 pertence simultaneamente a Baldoinus e ao sublema comes Flandriæ. |
| PG148 / 739 | 75 | 174 | validation_failed | `107, 162, in not.` aparece duas vezes na estrutura de referências de Chumnus, ancorada na mesma ocorrência. |
| PG113 / 644 | 71 | 90 | partial_extraction | Duplicações idênticas removidas; persistem âncoras ambíguas, números não estruturados e leituras incertas. |
| PG113 / 651 | 305 | 578 | partial_extraction | Estrutura válida; persistem entradas não ancoradas, ambiguidades e resíduos de OCR. |
| PG110 / 660 | 110 | 266 | validation_failed | O título grego do glossário, agora alinhado entre blocos, é ao mesmo tempo seção possuída e exclusão de contexto no corpo. |
| PG110 / 662 | 122 | 265 | validation_failed | `Leo 99, 13` tem página e linha preenchidas, mas tipo target_locator incompatível; a classificação de Leo como edição e série também requer exame. |
| PG110 / 664 | 110 | 327 | validation_failed | `518, 2` tem tipo editorial_page_line, mas os campos de página e linha estão nulos. |
| PG040 / 427 | 16 | 16 | validation_failed | Antverpiensis foi atribuída às referências sem declaração explícita vinculada à seção. As listas também foram agregadas em objetos de referência. |

PG040/427 contém ainda **157 propostas de correspondência entre edições** no DTO
derivado. Isso não representa 157 pares comprovados: há 115 ocorrências de
`ocr_ambiguous`, além de material residual. Nenhuma correspondência foi promovida.

Resultado agregado: **9 validation_failed e 2 partial_extraction**; nenhuma página
está pronta para importação. Inicialmente eram 10 validation_failed e uma parcial.
Resolver um erro de infraestrutura não elimina as dúvidas editoriais da resposta.

## Próximo trabalho e execução

Priorizar correções locais de página/linha e tipo de referência em PG110, com
evidência literal e regra de escopo. Depois revisar disputas entre pai/sublema em
PL010 e PG148, títulos de seção e pareamento das células de PG040. Não basta baixar
o limiar fuzzy ou aceitar qualquer namespace para liberar esses registros.

Reaproveitar as respostas salvas por meio da auditoria explícita. **Não repetir o
piloto pago para testar alterações do validador.** O fingerprint do executor inclui
o código: depois de alterações, `--resume` pode preparar chamadas novas em vez de
reutilizar o cache antigo. O auditor abaixo não possui caminho de chamada à API:

```bash
python scripts/audit_multimodal_reextraction.py \
  --run data/index_reextraction/pilot_v2_remaining11_001 \
  --out data/index_reextraction/pilot_v2_remaining11_audit_003
```

Usar um diretório de saída novo. `audit_002` já contém a análise final descrita aqui;
não é necessário executar esse comando novamente para consultá-la. Cada diretório
de tarefa contém `reading.json`, `extraction.json`, `alignment.json`,
`validation.json`, `canonical_report.json`, `diff.json` e `audit.json`.

Verificação: **195 testes passaram**, incluindo Chat Completions e Responses em
servidor HTTP de loopback no Native Lab MCP. Regressões cobrem XML entre blocos,
proteção de números, deduplicação conservadora, conflitos reais preservados,
cabeçalhos compartilhados, seções sem âncora, falha canônica e logs de cache.
Nenhuma chamada paga foi feita nesta revisão.
