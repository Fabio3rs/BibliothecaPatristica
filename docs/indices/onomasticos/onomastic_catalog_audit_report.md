# Relatório de Auditoria do Catálogo Unificado de Índices Onomásticos

Data de consolidação: 2026-11-10  
Escopo: Índices Onomásticos, Alfabéticos, Pessoas, Autores, Lugares, Assuntos e Citações das Coleções Patrísticas.  
Diretório de saída: `data/index_catalog/unified_onomastic_catalog_20261110/search.sqlite`  
Estado da etapa: **Etapa autônoma offline concluída**.

---

## 1. Distinção Editorial Fundamental: Índices Onomásticos vs. Catálogo de Obras

1. **Catálogo de Obras e Sumários (`patristic_indices.db`)**:
   - Contém apenas o *Ordo Rerum*, *Elenchus Auctorum et Operum* e *Index Capitum* dos volumes.
   - Trata-se de um índice estrutural de obras, indicando quais tratados compõem cada volume e onde começam/terminam.
   - **Não contém os verbetes granulares do conteúdo** (pessoas, conceitos teológicos, lugares, autores citados).
   - **Foi integralmente expurgado** deste catálogo para evitar contaminação por títulos de capítulos.

2. **Catálogo de Índices Onomásticos e Alfabéticos (`search.sqlite`)**:
   - É o catálogo verdadeiro de **verbetes detalhados, entidades e conceitos** impressos ao final dos tomos e nos grandes volumes de índices gerais da Migne (PL 218–221).
   - Na estrutura editorial da coleção Migne, **272 volumes** possuem índices onomásticos/alfabéticos impressos dedicados (os demais volumes não possuem índices alfabéticos locais porque foram indexados de forma consolidada nos quatro grandes volumes de índices da Patrologia Latina, PL 218 a 221).
   - O catálogo contém **344.276 verbetes onomásticos e temáticos puros**.

---

## 2. Resolução Mecânica Inter-Volumes (Regra das Folhas de Rosto)

Nas folhas de rosto dos índices gerais da Patrologia Latina (ex.: PL218, pág. 12), o editor declara a convenção universal das 231 Tabelas de Índices:
> *«...avec l'indication du volume [algarismo romano] et de la colonne [algarismo arábico] où chaque auteur se trouve dans notre Cours de Patrologie, indication commune à chacune des 231 Tables.»*

### Correção de Vínculos Autogerados por IA Anterior
A pipeline agêntica anterior tentava associar números de coluna como se fossem páginas locais dentro do próprio tomo do índice (gerando auto-vínculos errôneos em PL218).

Com o resolvedor mecânico [`tools/indexing/apply_mechanical_inter_volume_targets.py`](file:///homessddata/Projects/pdfocr/tools/indexing/apply_mechanical_inter_volume_targets.py):
- **27.327 vínculos foram reparados e redirecionados para os arquivos físicos reais dos volumes de destino**.
- Casos emblemáticos como:
  - `Dungalus Reclusus, CV, 474`: corrigido de `PL218-...-271.txt` para `PL105-...-241.txt` (onde está o cabeçalho *Liber Adversus Claudium Taurinensem*).
  - `Abælardus, CLXXVIII, 374`: corrigido para `PL178-...-194.txt` (coluna 374 em PL178).
  - `Petrus Abælardus, CLXXVIII, 1025`: corrigido para `PL178-...-819.txt`.

---

## 3. Métricas Atualizadas do Catálogo Onomástico

| Métrica | Base Anterior (`consolidated_search_20261106_001`) | Catálogo Onomástico Saneado (`unified_onomastic_catalog_20261110`) | Impacto e Qualidade |
|---|---:|---:|---:|
| **Volumes com Índices Onomásticos** | 273 (com ruído e duplicatas) | **272 volumes auditados** | Saneamento e isolamento estrito |
| **Total de Verbetes Onomásticos/Entidades** | 394.340 (brutos com clones) | **344.276 lemas limpos** | Saneamento de 10.278 itens de ruído e 4.271 clones |
| **Itens com Destino Físico Confirmado** | 271.174 (68,8%) | **319.558 (92,82%)** | **+48.384 destinos (+24,02 pp)** |
| **Vínculos Inter-Volumes Reparados** | 0 (auto-vínculos falsos) | **27.327 vínculos reancorados** | Ancoragem mecânica no tomo/coluna real |
| **Fila Residual para Embeddings** | 66.756 (sem diagnóstico) | **24.718 (estratificada por causa)** | **Redução de 63,0% nas pendências** |
| **Registros de Puro Ruído (dígitos/símbolos)** | 10.278 | **0** | **100% eliminados** |
| **Megablocos Concatenados (>120 chars)** | 10.193 | **0** (desdobrados em 33.123 verbetes) | **100% resolvidos** |
| **Índice Full-Text Search (FTS5)** | Parcial | **Completo (`label`, `section`, `ref_raw`, `volume`)** | Consultas diretas por lema, volume e seção |

---

## 4. Estratificação da Fila Residual Atual (24.718 Casos)

Com a resolução mecânica das 27.327 referências inter-volumes, a fila residual caiu para 24.718 itens:
- **`missing_column_map` (16.890 casos)**: Volumes locais que ainda possuem lacunas nos cabeçalhos OCR das colunas.
- **`unresolved_remission` (4.412 casos)**: Remissões remissivas (`vide`, `v.`, `idem`, `ibid.`).
- **`insufficient_evidence` (2.610 casos)**: Verbetes descritivos sem numeração impressa.
- **`ocr_defect` (792 casos)**: Ruído tipográfico no lema impedindo casamento léxico.
- **`illegible_ref` (10 casos)**: Números com notações de ilegibilidade no impresso.
- **`homonym_disambiguation` (4 casos)**: Homônimos densos requerendo desambiguação semântica.

---

## 5. Instruções para o Usuário: Execução do Qwen3 e Reconciliação

### Passo 1: Gerar os Embeddings com Ollama Ativo

Quando o servidor Ollama estiver rodando localmente (`http://localhost:11434`):

```bash
PYTHONPATH=. python3 tools/indexing/qwen_embedding_batch_runner.py \
  --queue-db data/index_catalog/unified_onomastic_catalog_20261110/search.sqlite \
  --embeddings-db data/index_catalog/qwen_embeddings.sqlite \
  --ollama-url http://localhost:11434/api/embed \
  --model qwen3-embedding:8b \
  --batch-size 32
```

### Passo 2: Reconciliar Resultados Semânticos e Destinos

Após a conclusão da geração dos vetores:

```bash
PYTHONPATH=. python3 tools/indexing/semantic_candidate_reconciler.py \
  --catalog-db data/index_catalog/unified_onomastic_catalog_20261110/search.sqlite \
  --embeddings-db data/index_catalog/qwen_embeddings.sqlite \
  --out-report data/index_catalog/reconciliation_summary.json
```
