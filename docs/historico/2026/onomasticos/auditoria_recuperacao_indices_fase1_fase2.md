# Relatório de Auditoria, Classificação e Priorização por ROI (Fases 1 e 2)
**Data:** 11 de Novembro de 2026  
**Banco Experimental Auditado:** `data/index_catalog/unified_onomastic_catalog_20261110/search.sqlite`  
**Escopo:** Catálogo Onomástico e Alfabético Unificado da Coleção Patrística (PL, PG, PO)

---

## 1. FASE 1 — Auditoria Geral e Estado Atual do Catálogo

### 1.1 Métricas Globais do Banco Experimental
- **Total de verbetes catalogados:** `344.276`
- **Total de volumes representados:** `272`
- **Verbetes com destinos físicos confirmados (`with_destinations`):** `331.847` (**96,39%**)
- **Fila residual pendente (`source_only`):** `12.429` (**3,61%**)
- **Registros em `candidate_storage`:** `781.962`
- **Status da `residual_embedding_queue`:**
  - `confirmed`: 12.289
  - `pending`: 12.429

### 1.2 Distribuição do Resíduo por Volumes
O resíduo de 12.429 itens não está uniformemente disperso; **71,0% (8.826 itens)** concentra-se em apenas **25 volumes**.

| Ranking | Volume | Total Verbetes | Pendentes (`source_only`) | Confirmados | Cobertura Atual |
| :---: | :--- | :---: | :---: | :---: | :---: |
| 1 | **PL015** | 2.989 | **1.206** | 1.783 | 59,7% |
| 2 | **PL074** | 4.045 | **844** | 3.201 | 79,1% |
| 3 | **PG086.02** | 969 | **606** | 363 | 37,5% |
| 4 | **PL088** | 552 | **543** | 9 | 1,6% |
| 5 | **PL140** | 534 | **534** | 0 | 0,0% |
| 6 | **PL167** | 2.814 | **478** | 2.336 | 83,0% |
| 7 | **PL221** | 6.469 | **454** | 6.015 | 93,0% |
| 8 | **PL077** | 11.692 | **349** | 11.343 | 97,0% |
| 9 | **PG095** | 561 | **337** | 224 | 39,9% |
| 10 | **PG110** | 2.503 | **302** | 2.201 | 87,9% |
| 11 | **PG104** | 4.624 | **298** | 4.326 | 93,6% |
| 12 | **PL183** | 2.038 | **290** | 1.748 | 85,8% |
| 13 | **PG016.03** | 642 | **268** | 374 | 58,3% |
| 14 | **PL027** | 2.630 | **231** | 2.399 | 91,2% |
| 15 | **PL218** | 5.017 | **225** | 4.792 | 95,5% |
| 16 | **PL045** | 296 | **210** | 86 | 29,1% |
| 17 | **PL161** | 229 | **207** | 22 | 9,6% |
| 18 | **PL061** | 1.297 | **201** | 1.096 | 84,5% |
| 19 | **PG117** | 1.578 | **199** | 1.379 | 87,4% |
| 20 | **PG111** | 1.638 | **193** | 1.445 | 88,2% |
| 21 | **PL105** | 316 | **189** | 127 | 40,2% |
| 22 | **PG014** | 2.049 | **186** | 1.863 | 90,9% |
| 23 | **PL011** | 1.294 | **167** | 1.127 | 87,1% |
| 24 | **PG046** | 1.470 | **161** | 1.309 | 89,0% |
| 25 | **PG135** | 3.362 | **148** | 3.214 | 95,6% |
| — | **Outros 163 vols** | 280.976 | **3.603** | 277.373 | 98,7% |

---

## 2. FASE 2 — Classificação Taxonômica das Causas e Priorização por ROI

Auditamos todos os 12.429 registros pendentes individualmente e agrupamos as falhas em categorias com causa editorial idêntica:

| Categoria | Descrição / Causa Editorial | Registros | % Resíduo | Complexidade | ROI |
| :--- | :--- | :---: | :---: | :---: | :---: |
| **CAT-1: Seções em Negrito Inter-volumes (PL074 ↔ PL073)** | *Vitae Patrum* (Rosweyde). O índice em PL074 remete a números de 1 a 1100 em negrito no texto de PL073 e PL074. | 844 | 6,8% | Baixa | **Máximo** |
| **CAT-2: Seções em Negrito Inter-volumes (PG086.02 ↔ PG086.01)** | Índices em PG086.02 (*Timotheus*, *Theodorus*, *Evagrius*) remetem a números em negrito (377-425) em PG086.01. | 606 | 4,9% | Baixa | **Máximo** |
| **CAT-3: Coleções Canônicas Duplas (PL088)** | *Breviatio Ferrandi* (cânones 1-232, arqs. 413-420) e *Breviarium Cresconii* (cânones 1-300, arqs. 422-500). | 543 | 4,4% | Baixa | **Muito Alto** |
| **CAT-4: Tabelas de Capitula para Corpos de Livros (PL140)** | *Decretum* de Burcardo de Worms: tabelas de títulos nos arqs. 337, 367 remetem a `CAP. <Romano>` no corpo textual. | 534 | 4,3% | Baixa | **Muito Alto** |
| **CAT-5: Edição Maurina Cumulativa Inter-volumes (PL015 ↔ PL014)** | Obras de Santo Ambrósio. Índice cumulativo em PL015 remete a páginas beneditinas (1-850 em PL014 e 851-1550 em PL015). | 1.206 | 9,7% | Média | **Muito Alto** |
| **CAT-6: Colunas Migne com Desvio Local ou Ruído de Cabeçalho** | Números inteiros diretos onde o cabeçalho OCR do arquivo de destino tem leve ruído ou gap. | 4.184 | 33,7% | Média | **Alto** |
| **CAT-7: Índices Gerais Multi-Volume da Patrologia Latina (PL218, PL221)** | Índices gerais que citam Tomo Migne (em romano) + Coluna (ex: `CCLXXX, 727`, `CXXXI, 1704`). | 868 | 7,0% | Média | **Alto** |
| **CAT-8: Divisões Internas Canônicas / Livros e Capítulos** | Citações do tipo `lib. viii`, `cap. iv`, `c. 20` em autores como Ivo de Chartres e Gregório Magno. | 489 | 3,9% | Média | **Médio** |
| **CAT-9: Paginação Crítica / Bekker (PG104 Photius)** | Índices de edições críticas com colunas `a` e `b` (ex: `554 a.`, `577 a.` em Fócio). | 363 | 2,9% | Média | **Médio** |
| **CAT-10: Propagação de `ibid` Contextual** | Registros `ibid` cujo registro predecessor foi confirmado após as novas resoluções. | 180 | 1,4% | Baixa | **Médio** |
| **CAT-11: Remissões Cruzadas Residuais (`Vide : ...`)** | Remissões conceituais cujos alvos foram ou serão promovidos nas fases mecânicas. | 44 | 0,4% | Baixa | **Médio** |
| **CAT-12: Casos Filológicos Especiais e Resíduo Amorfo** | OCR truncado, anotações marginais fragmentárias e referências inconclusivas. | 2.568 | 20,7% | Alta | **Baixo** (Fila Humana) |

---

## 3. Análise Detalhada das Categorias de Maior ROI

### CAT-1: Seções em Negrito de *Vitae Patrum* (`PL074` ↔ `PL073`)
- **Evidência Editorial**:
  No arquivo `PL074/text/dc168a43-7322-4439-b828-9776c13dbc96-640.txt`, a advertência expressa rege todos os índices:
  > *« Revocatur lector ad numeros crassiori charactere in textu expressos. »*
- **Amostra Real**:
  - `Amma Tuor` → ref: `777`
  - `Achillas episcopus Alexandrinus` → ref: `926`
  - `Agathon` → ref: `490, 512, 514, 525... 1005`
  - `Xenodochium in monte Nitriæ` → ref: `713`
  - `Inflavit in eum spiraculum vitæ` → ref: `259`
- **Mapeamento Físico Comprovado**:
  A numeração em negrito de Rosweyde (1 a ~900) encontra-se impressa diretamente no texto de `PL073`.
  Exemplo verificado: A seção `259` está no arquivo `PL073/text/0e1904c7-260b-4a12-bf6b-c2ffe74926cd-240.txt`, coluna 471 (`259 Quod autem ex me quæsivisti...`).
- **Garantia contra regressão**: Mapeamento 1:1 rigorosamente monotônico e auditável.

### CAT-2: Seções em Negrito de `PG086.02` ↔ `PG086.01`
- **Evidência Editorial**:
  No arquivo `PG086.02/text/fca24595-e11e-4b86-bf79-a644e530a865-816.txt`, a advertência é explícita:
  > *« INDEX HÆRETICORUM ET AUCTORUM QUORUM MENTIO FIT IN LIBRO TIMOTHEI DE RECEPTIONE HÆRETICORUM. Revocatur Lector ad numeros crassiori charactere in textu expressos. »*
- **Amostra Real**:
  - `Acephali` → ref: `396, 397, 399, 400, 406, 421`
  - `Aetius` → ref: `395`
  - `Letoius Melitenensis` → ref: `401`
  - `Gregorius Armeniæ` → ref: `423`
- **Mapeamento Físico Comprovado**:
  O tratado de Timóteo com as seções 377 a 425 está impresso em `PG086.01` nos arquivos `d5d0-012.txt` a `d5d0-043.txt`.
  Exemplo verificado: `Aetius (395)` está no arquivo `PG086.01/...-025.txt`; `Letoius (401)` no `...-030.txt`; `Gregorius (423)` no `...-042.txt`.

### CAT-3: Coleções Canônicas Duplas (`PL088`)
- **Evidência Editorial**:
  No arquivo `PL088/text/4821b51c-304e-447a-a7b4-2c196d2e17ac-664.txt`:
  > *« INDEX RERUM QUÆ CONTINENTUR IN FERRANDI BREVIATIONE CANONUM, ET CRISCONII BREVIARIO CANONICO. »*
- **Amostra Real**:
  - `Accubitus in Ecclesia prohibiti` → ref: `216 —` (Cânon 216 em Ferrando)
  - `Abrenuntiantes qui ad sæculum revertuntur` → ref: `— 78` (Cânon 78 em Crescônio)
  - `Aborsum quæ necant mulieres` → ref: `152 103` (Cânon 152 em Ferrando, Cânon 103 em Crescônio)
- **Mapeamento Físico Comprovado**:
  - Ferrando: arquivos `cb25-413.txt` a `cb25-420.txt` (colunas 817-832).
  - Crescônio: arquivos `cb25-422.txt` a `17ac-500.txt` (colunas 833-1000+).

### CAT-4: Títulos de Capitula para Capítulos (`PL140`)
- **Evidência Editorial**:
  No arquivo `PL140/text/1de309b4-9479-4592-95dd-0023dfa3c661-337.txt`:
  > *« DECRETORUM LIBRI XX. — LIBER TERTIUS. »*
- **Amostra Real**:
  - `Quid sit Ecclesia` → ref: `I`
  - `De primitiva Ecclesia` → ref: `II`
  - `Quod Constantinus primus imperatorum...` → ref: `V`
  - `Ut nullus ecclesiam ædificet...` → ref: `VI`
- **Mapeamento Físico Comprovado**:
  O corpo de cada livro inicia páginas adiante (ex: Liber III inicia no arquivo `1de309b4-9479-4592-95dd-0023dfa3c661-341.txt`), onde se encontram: `CAP. I. -- Quid sit Ecclesia`, `CAP. II. -- De primitiva Ecclesia`, etc.

### CAT-5: Edição Maurina de Santo Ambrósio (`PL015` ↔ `PL014`)
- **Evidência Editorial**:
  O *Index Rerum et Sententiarum* no final de `PL015` (arquivos 538 a 559) cobre o *Tomus Primus* inteiro da edição de Paris (Maurinos).
  Fórmula: `[Texto], [Página Beneditina], [Número de Parágrafo]`.
- **Amostra Real**:
  - `HUNNORUM seu Chunnorum populi aleæ solius legibus obediunt, 603, 39.`
  - `Aliud est dignum se præmio dicere, aliud indignum injuria, 1171, 10.`
  - `Hospitalia jura servanda, 101, 51.`
- **Mapeamento Físico Comprovado**:
  - Páginas 1 a ~850: Obras contidas em `PL014` (ex: *De Tobia*, arq. 391, traz a página beneditina 603-604 e o parágrafo 39).
  - Páginas ~851 a 1550: Obras contidas em `PL015`.

---

## 4. Fila Separada para Intervenção Humana / Filológica (CAT-12)
Os **2.568 itens** da CAT-12 incluem:
- Citações abreviadas de difícil interpretação sem contexto externo (ex: `Leo 8, 8`, referindo-se a edições exteriores de Leão Gramático não embutidas na Migne).
- Fragmentos onde o OCR do índice foi degradado a ponto de faltarem caracteres numéricos essenciais.
- Citações a tratados perdidos ou apêndices espúrios.
Esses itens serão mantidos intocados em `source_only` e organizados em relatório com snippets completos para avaliação manual futura.

---

## 5. Plano de Execução da FASE 3 em Ordem de ROI Decrescente

1. **Sprint 1 (ROI Máximo):** Conector Inter-Volumes de Seções em Negrito:
   - `PL074` ↔ `PL073` (*Vitae Patrum*, 844 itens)
   - `PG086.02` ↔ `PG086.01` (*Timotheus*, *Theodorus*, *Evagrius*, 606 itens)
   - *Impacto esperado:* +1.450 itens confirmados (+0,42%).
2. **Sprint 2 (ROI Muito Alto):** Conector de Coleções Canônicas Duplas:
   - `PL088` (Ferrando / Crescônio, 543 itens)
   - *Impacto esperado:* +540 itens confirmados (+0,16%).
3. **Sprint 3 (ROI Muito Alto):** Conector de Capitula para Corpos Textuais:
   - `PL140` (Burcardo de Worms, 534 itens)
   - *Impacto esperado:* +530 itens confirmados (+0,15%).
4. **Sprint 4 (ROI Muito Alto):** Conector Maurino Santo Ambrósio:
   - `PL015` ↔ `PL014` (1.206 itens)
   - *Impacto esperado:* +1.150 itens confirmados (+0,33%).
5. **Sprint 5 (ROI Alto):** Recuperador Mecânico de Colunas Migne com Desvio Local (CAT-6):
   - 4.184 itens distribuídos entre os demais volumes com pequenas variações de cabeçalho.
   - *Impacto esperado:* +3.000 a +3.800 itens confirmados (+0,90% a +1,10%).
6. **Sprint 6 (Propagação Automática):**
   - Propagação de `ibid` (CAT-10, 180 itens) e referências cruzadas `Vide` (CAT-11, 44 itens).

**Estimativa Global ao Final das Fases:**
- Itens confirmados: **>338.500** (cobertura global saltando de **96,39%** para **>98,3%**).
- Resíduo pendente reduzido de 12.429 para **<5.700** itens (basicamente o resíduo estritamente humano).
