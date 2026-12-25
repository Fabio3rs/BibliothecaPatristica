# PL058 — conciliação das entradas recuperadas e aplicação dos mapas

Rodada mecânica de 2026-11-06. Resultado vigente:
`data/index_entry_parser/pl058_reconciled_links_002/`. A rodada001 é intermediária.
Nenhum banco anterior, OCR, resolvedor de produção ou vínculo publicado foi alterado.
Não houve inferência.

## Conciliação por fonte e ocorrência

Entrada: as77 unidades de `pl058_boundary_entries_002`, com80 grupos literais de
referências e sete remissões preservadas nos registros originais. Os candidatos
continuam sem certificação de segmentação, grafia ou atribuição semântica.

O script lê o `config.json` de `global_targets_001` e consulta **somente leitura**
as fontes correspondentes nos dois runs selecionados de `experiments.sqlite` e
em `recovered_consolidation_003/structured/index.sqlite`. A precedência é a mesma
do survey: run posterior substitui anterior; seleção consolidada tem precedência.
As fontes exatas de566/611 não constam de nenhuma dessas três seleções.

| Arquivo físico | Unidades selecionadas anteriormente | Unidades acrescentadas |
|---|---:|---:|
|PL058/566|0|68|
|PL058/611|0|9|

Reutilizamos `merge_page`, que confere hash, spans e ausência de sobreposição.
Até uma coincidência exata com uma entrada anterior interrompe a execução para
seleção explícita de versão; não se escolhe a extração com mais registros.

O resultado é uma **seleção suplementar de duas páginas**, não uma cópia nem
substituição da seleção global. `selection.json` permite reutilizar o contrato de
consolidação existente posteriormente. Não se deve apontar uma campanha global
para esse suplemento como se ele contivesse todos os volumes.

## Roteamento editorial e resultados

O perfil [`pl058_recovery_routes_v1.json`](../../../data/pl058_recovery_routes_v1.json)
associa explicitamente cada seção aos seus mapas. Victor usa Passio, Admonitio,
Notitia e notas; Gennadius usa exclusivamente seu mapa de notas Elmenhorst.
Não há fallback para um cabeçalho com número igual ou para outra seção.

Antes do uso, os mapas têm fontes OCR, provas editoriais e hashes das imagens
revalidados. Cada ocorrência também precisa estar dentro dos limites físicos e
literais da região de índice do respectivo perfil. Um mapa obsoleto requer
reconstrução; seus arquivos não são reaproveitados silenciosamente.

Dos80 grupos:

- **73** são listas numéricas simples elegíveis, produzindo123 ocorrências;
- **4** contêm `ibid.` e permanecem dependentes de contexto;
- **1** conserva `155,`, cuja pontuação terminal não passa pela gramática estrita;
- **2** pertencem à entrada `Abbir Germanicianæ...`, com conflito de leitura
  registrado. Toda a entrada foi bloqueada antes da busca, incluindo a cláusula
  `Successus, 73. 151.`. Não se substituiu157 por137 automaticamente.

| Resultado por ocorrência numérica elegível | Victor566 | Gennadius611 | Total |
|---|---:|---:|---:|
|Janela com limites conferidos, fora da faixa duplicada|0|5|5|
|Alternativa na faixa editorial duplicada55–64|18|0|18|
|Apenas diagnóstico por sequência|0|13|13|
|Limite ausente ou ambíguo|0|11|11|
|Fora dos pilotos numéricos disponíveis|76|0|76|
|Total|94|29|123|

As23 ocorrências com `candidate_files` incluem18 ambiguidades de Victor. As13
baseadas apenas em sequência ficam em `diagnostic_files`, separadas. Em todos
os casos, `verified=false` e `import_ready=false`.

As cinco janelas de Gennadius são:

| Proprietário literal | Número interno | Arquivos candidatos |
|---|---:|---|
|Vigilius martyr|103|506|
|Vigilius martyr|105|507|
|Vincentius Lirinensis|103|506|
|Vincentius Lirinensis|104|506–507|
|Walafridus Strabo|97|504|

São janelas entre marcadores, não certificação de que a passagem trata do verbete.
O marcador seguinte pode estar no segundo arquivo, que é conservado para não
perder a continuação anterior a ele. A resolução de55–64 continua exigindo
comparação das ramificações editoriais; uma única ramificação delimitada não
significa unicidade.

## Banco, busca e reexecução

```bash
python scripts/reconcile_recovered_section_links.py \
  --out data/index_entry_parser/pl058_reconciled_links_replay_003
```

Opções: `--recovery`, `--baseline-config`, `--routes`, `--root` (raiz do repositório)
e `--out`. Exige diretório novo. Após correção do OCR, reexecute a recuperação,
revise a fila visual e reconstrua os mapas afetados antes desta etapa. Revisão
visual antiga com hash divergente é recusada.

O SQLite novo, em `structured/index.sqlite`, reutiliza o consolidado existente:
77 unidades,80 cláusulas e80 grupos de referências, FTS de unidades/cláusulas,
fontes e JSON originais. As sete remissões continuam no JSON original das
unidades, sem virar referências materiais. Nove unidades têm texto fora das
cláusulas materiais: isso inclui remissões e os fragmentos já documentados,
não nove novas falhas de OCR.

Duas tabelas suplementares guardam os resultados dos mapas:

- `recovered_reference_routes`:80 grupos, status e evidências;
- `recovered_numeric_candidates`:123 ocorrências, referenciadas por chave
  estrangeira ao grupo, com ramificações e caminhos candidatos/diagnósticos.

Exemplo de consulta local:

```sql
SELECT r.owner_raw, n.number, n.status, n.evidence_json
FROM recovered_numeric_candidates n
JOIN clause_reference_rows r USING(reference_id)
WHERE r.owner_raw LIKE '%Vigilius%';
```

Artefatos adicionais: `reference_routes.jsonl`, `reconciliation.json`, `pages/`,
`selection.json`, `manifest.json`, `summary.json`, `report.md` e os exports/amostra
do consolidador em `structured/`. O manifesto registra hashes dos inputs, mapas,
código e dependências. Os relatórios das rodadas não são cumulativos.

## Validação e próximo alvo

**65 testes passaram**, cobrindo recuperação, conciliação, consolidação, mapas e
composição Victor. Incluem recusa de sobreposição, fonte obsoleta, mapa obsoleto,
arquivo fora das fontes do mapa, roteamento entre seções, intervalos/ibid não
expandidos, bloqueio por conflito e banco isolado. `foreign_key_check` não apontou
problemas; `quick_check` retornou `ok`; a busca FTS porVigilius recuperou duas unidades.

O maior grupo pendente deste suplemento são **76 números de Victor fora dos pilotos
atuais**. Próxima investigação: agrupar esses números pelas séries explicadas nos
avisos e ampliar os mapas das notas, começando por trechos com marcadores presentes
no OCR. A checagem dos13 diagnósticos de Gennadius é outro alvo delimitado.
Esse suplemento não muda automaticamente as estatísticas globais nem os vínculos
anteriormente resolvidos.
