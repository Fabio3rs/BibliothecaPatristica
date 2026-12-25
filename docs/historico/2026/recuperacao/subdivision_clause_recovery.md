# Recuperação mecânica de cláusulas com subdivisões minúsculas

Rodada de 2026-11-05. A recuperação e a alteração de OCR foram adiadas a pedido do usuário. Esta etapa usa exclusivamente o texto disponível e não chama inferência, modifica OCRs ou escreve nos bancos de origem.

## Escopo e resultado

Entrada: `data/index_entry_parser/recovered_consolidation_003/structured/index.sqlite`, aberta com `mode=ro` e `query_only`. Das 480 páginas selecionadas, 457 foram examinadas; as 23 páginas com versões locais explícitas de PG046/PL217 foram preservadas sem nova interpretação. Fontes cujo hash tenha mudado recebem `source_changed_deferred`, sem tentativa de reparo ou reaproveitamento de spans antigos. Nesta execução não houve fontes alteradas.

Resultado selecionado: `data/index_entry_parser/subdivision_clauses_004/`.

| Volume | Páginas com propostas | Cláusulas candidatas |
|---|---:|---:|
| PG104 | 28 | 3.237 |
| PL003 | 3 | 119 |
| Total | 31 | 3.356 |

Dessas propostas, 3.245 provêm de resíduos e 111 de texto ainda sem atribuição dentro de unidades existentes. Elas permanecem separadas do consolidado anterior. Não somar como novos verbetes: uma cláusula pode depender de um lema ou sublema anterior, ainda não identificado.

O reconhecimento se aplica a 139 trechos com assinatura repetida compatível. Neles, os 166.046 caracteres foram particionados exatamente: 111.869 em propostas e 54.177 em trechos restantes. As propostas abrangem 95.474 caracteres não brancos. Esses denominadores são locais aos trechos qualificados, não ao corpus nem às 480 páginas inteiras. A contabilização não significa que todo o texto impresso foi recuperado.

## Gramática e garantias

Arquivos novos:

- `tools/indexing/subdivision_clause_recovery.py`
- `scripts/recover_subdivision_clauses.py`
- `tests/test_subdivision_clause_recovery.py`

O detector exige pelo menos três ocorrências de números com subdivisões minúsculas `a/b` no mesmo bloco principal e escopo regional candidato compatível. Não há lista fixa de volumes. Ele reutiliza a leitura dos blocos XML, a validação de spans, os hashes e os formatos de proveniência já existentes.

Reconhece exemplos como `350 b.`, `10 a, 335 a, 468 b.`, `580 a — 581 b.` e `I, 296 a.`. Preserva `484 a, b.` sem preencher automaticamente o número omitido. Tomos e subdivisões ficam literais; não há conversão de edição nem busca de destinos.

Cada proposta contém o texto integral da cláusula, o proprietário literal, um grupo de referências e seus spans próprios. Hifenização e quebras do OCR permanecem intactas. As relações com a unidade ou resíduo de origem são explícitas. A hierarquia de lema/sublema e a continuidade ficam pendentes.

São recusados, entre outros:

- números não atribuídos dentro do proprietário;
- listas truncadas e qualificadores que a gramática não representa integralmente;
- `ibid.`, `ib.`, `cf.`, `vide` e `v.` no contexto do proprietário;
- marcadores de outros localizadores, como `cod.`;
- namespace romano interrompido antes de outra cláusula;
- fragmentos iniciais minúsculos, fronteiras de parágrafos e títulos editoriais.

Exemplo de regressão real: `Lacrimarum ... I,` seguido de `Larriz ... II, 96 a.` não pode virar um único proprietário para `II, 96 a.`. Outro: em `CATAPHRYGÆ, II, 72 a.`, `II` pertence ao localizador literal.

## Comparação e validação

O ensaio inicial `_001` propôs 3.422 cláusulas. A inspeção textual e os testes negativos retiraram 66 propostas; 120 localizadores mantidos foram ajustados para incluir o prefixo romano. O detalhamento está em `development_diff.json`. Execuções `_001`–`_003` são intermediárias e não devem ser somadas ao resultado `_004`.

Passaram 87 testes focados, incluindo 21 desta família. Foram conferidos hashes, spans, conservação exata dos caracteres e leitura somente para consulta dos dados de entrada. `clauses.sqlite` usa WAL, passou `quick_check` e não tem violações de chaves estrangeiras. Não há sobreposição entre propostas nem com referências anteriormente atribuídas no consolidado, conforme `overlap_audit.json`.

Foi inspecionada uma amostra textual de desenvolvimento e os maiores proprietários produzidos. Essa inspeção encontrou os casos negativos acima; não é uma medição cega de precisão. Não houve nova conferência visual nesta rodada. `review_sample.json` guarda outra seleção reproduzível, seed 73, com até oito propostas por volume e estado não revisado.

## Reprodução e consultas

```bash
python scripts/recover_subdivision_clauses.py \
  --db data/index_entry_parser/recovered_consolidation_003/structured/index.sqlite \
  --out data/index_entry_parser/subdivision_clauses_proxima
```

Usar um diretório novo. Não é necessário configurar chaves.

Saídas: `clauses.sqlite`, `proposals.jsonl`, `exclusions.jsonl`, `accounting.jsonl`, `pages.jsonl`, `source_inventory.jsonl`, `summary.json`, `manifest.json`, `review_sample.json` e `report.md`. Os relatórios de comparação e sobreposição desta rodada estão junto dessas saídas. A tabela `clauses` tem proprietário, referência literal, offsets e vínculo com a origem; `clause_search` oferece busca FTS.

Exemplo SQL:

```sql
SELECT p.volume, p.physical, c.owner_raw, c.reference_raw, c.origin_kind
FROM clauses c JOIN pages p USING(source)
WHERE p.volume = 'PG104'
ORDER BY p.physical, c.char_start;
```

## Próximos alvos mecânicos

As [notas editoriais próximas aos índices](../../../indices/extracao/index_editorial_conventions.md) foram examinadas posteriormente, com citações, hashes e conferência dos fac-símiles. PL003 explica tomo/coluna/subdivisão; PG104 remete à numeração maior intercalada no texto latino; PL088 apresenta cabeçalhos de duas obras e uma transição interna para concordância. Essas evidências têm escopo de seção, sem interpretação global automática.

As [extensões de duas colunas, remissões e dependências](../parser/index_literal_extensions.md) já têm uma rodada experimental separada. O parágrafo abaixo registra os alvos originais; consultar o novo relatório para resultados e limitações atuais.

As remissões e os localizadores abreviados recusados podem ganhar gramáticas próprias, conservando contexto e ambiguidade. Outra família observada é a de linhas com duas colunas numéricas em PL088, cujos números e travessões precisam permanecer separados até identificar a convenção de cada coluna. A consolidação desta rodada com as versões anteriores exige seleção por ocorrência, especialmente para as 111 cláusulas internas a registros existentes. Nenhuma dessas etapas depende de corrigir agora o OCR.
