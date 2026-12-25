# Análise e Desconcatenamento de Índices Onomásticos e Alfabéticos

**Data:** 10 de Novembro de 2026  
**Status:** Diagnóstico concluído, parser corrigido implementado e validado em dry-run (100% somente leitura).  
**Bases Analisadas:**
- `data/index_catalog/consolidated_search_20261106_001/search.sqlite` (4,1 GB)
- `data/alphabetical_indices.db` (349 MB)
- `data/ocr_versions.db` (10,9 GB)
- `data/tesseract.db` (4,6 GB)
- Fac-símiles originais (`teste/P*/images/*.png`) e OCRs pós-processados (`teste/P*/text/*.txt`)

---

## 1. Contexto e Motivação

Durante a revisão do catálogo consolidado de busca (`consolidated_search_20261106_001`), levantou-se a suspeita de que diversos verbetes estavam **indevidamente concatenados** em megablocos dentro do campo `label` da tabela `items`, comprometendo a granularidade semântica da busca e a precisão do índice.

O objetivo desta sessão foi:
1. Realizar um diagnóstico profundo e detalhado sem realizar qualquer edição destrutiva (acesso 100% *readonly*).
2. Investigar a causa mecânica do agrupamento no código dos scripts de extração.
3. Confrontar o catálogo consolidado com o banco estruturado alternativo (`data/alphabetical_indices.db`).
4. Verificar a rastreabilidade direta do OCR e do fac-símile físico (`.png`).
5. Desenvolver e validar em *dry-run* um parser corrigido com regras estendidas de notação Migne, des-hifenização de quebras de linha e herança contextual de `ibid.`.

---

## 2. Diagnóstico Quantitativo das Concatenações

Uma varredura estatística e sintática em todo o `search.sqlite` revelou:

- **Total de registros no consolidado:** 394.340 itens.
- **Itens com sintomas graves de concatenação:** **29.920 itens (7,59%)**.
- **Distribuição nos volumes mais críticos:**
  - `PL014`: **71,6%** dos itens concatenados.
  - `PL165`: **42,5%** dos itens concatenados.
  - `PG038`: **42,4%** dos itens concatenados.
  - `PL052`: **35,2%** dos itens concatenados.
  - `PL007`: **29,9%** dos itens concatenados.
  - `PL128`: **28,6%** dos itens concatenados.
  - `PL010`: **20,6%** dos itens concatenados (1.429 verbetes afetados).
  - `PL002`: dezenas de megablocos de 1.080 caracteres agrupando 15 a 20 autores em cada registro.

### Casos Emblemáticos Identificados:

1. **`PL002` (página 706):**
   O item `11e61673bd90fd80` e o item `2745cd071c181b9a` receberam o seguinte bloco de 1.080 caracteres:
   > `ARISTOTELES, in Dialectica... ARIUS, II, 742 A. CALLINICUS... CEBES in Pinace... CHRYSIPPUS... CLEANTES... CRATIPPUS... CRITIAS... CRITOLAUS... DEMOCRITUS... DICÆARCHUS... DIOGENES... EMPEDOCLES... EPICHARMUS... EPICURUS...`
   Quinze filósofos foram gravados sob um único rótulo atribuído à referência `795` (e duplicado para a referência `942`).
2. **`PG002` (página 639):**
   Sete conceitos gregos inteiros (`Νεῖλος`, `νεκρομαντεία`, `νεκυομαντία`, `Νέμεσις`, `νεομηνία`, `Νηρεὺς`, `Νικήτης`) foram aglutinados como um só verbete com referência `282`.
3. **`PL010` (página 513):**
   Textos de sumários analíticos de 13 mil caracteres engoliram dezenas de itens independentes.

---

## 3. Causa Raiz Mecânica no Parser Original

Ao rastrear o código em `tools/indexing/entry_parser_experiment.py` e nos geradores de *survey global*, identificaram-se duas falhas conceituais:

1. **Suposição de quebra por linha dupla (`\n\n`):**
   ```python
   def paragraphs(body):
       for separator in re.finditer(r"\n[ \t]*\n", body): ...
   ```
   No OCR estruturado em `<bloco>`, as linhas dos verbetes são separadas por `\n` simples. Como não havia linhas duplas entre cada entrada, a função tratou colunas inteiras de 20 a 50 verbetes como um único parágrafo contínuo.

2. **Regex de referência cega para a paginação da Migne:**
   A regex antiga de fim de verbete (`REF_END`) exigia um número puro seguido de ponto final:
   ```python
   ATOM = r"\d{1,4}(?:\s*[-–—]\s*\d{1,4})?..."
   REF_END = re.compile(rf",\s*(?P<refs>(?:{ATOM}|ibid\.?)...)\.")
   ```
   Como a maioria das referências da Patrologia Migne utiliza **letras de zona de coluna (`A`, `B`, `C`, `D`)** e **algarismos romanos de tomo** (ex.: `II, 260 B.`, `I, 512 A.`, `II, 742 A.`), a regex falhava em reconhecer os pontos finais dos verbetes intermediários. O cursor continuava avançando até encontrar, muito tempo depois, um número acidental sem letra de coluna (ex.: `942.`), engolindo todos os autores anteriores de uma só vez.

---

## 4. Comparação entre as Bases e Simbiose dos Dois Bancos

Ao cruzar `search.sqlite` e `data/alphabetical_indices.db`, revelou-se uma complementaridade direta:

```
alphabetical_indices.db (349 MB)                 search.sqlite (4,1 GB)
--------------------------------                 ----------------------
+ Verbetes lematizados limpos                    - ~29.920 rótulos concatenados
+ Seções e nós tipados                           - Verbetes intermediários ausentes
- 97,4% das referências ÓRFÃS                    + 928.906 links de arquivos físicos
  (sem arquivo físico .txt resolvido)              resolvidos e pontuados no corpus
- Cobre apenas 97 volumes (74 com entradas)      + Cobre 273 volumes
```

- No `PL002`, o `alphabetical_indices.db` tinha os verbetes perfeitamente decompostos (`lemma='BARUCH'`, `lemma='ARITHMI'`), mas com `locator_status='unresolved'`.
- O `search.sqlite` possuía os arquivos de destino resolvidos para as coordenadas numéricas, mas mantinha o texto do verbete concatenado.
- Os dois bancos podem, portanto, enriquecer-se mutuamente.

---

## 5. Rastreabilidade Físico-Visual e Tríplice Fonte

Foi validada a capacidade de inspecionar a imagem do fac-símile em tempo real no contexto da conversa:
1. **Fac-símile Visual (`teste/P*/images/*-{pagina}.png`):** Carregado diretamente via multimodalidade (`read_file`), confirmando o layout de duas colunas com *hanging indent* (recuo francês) e autores em versalete/caixa alta negrito.
2. **OCR Pós-Processado (`teste/P*/text/*-{pagina}.txt`):** XML com coordenadas `<bloco tipo="texto_principal" bbox="...">`. O texto do OCR estava correto; o erro residia apenas no agrupador do parser.
3. **Tesseract Migne Bruto (`data/tesseract.db` e `data/ocr_versions.db`):** 337.644 páginas de cache com o modelo especialista `migne`. Útil para validação cruzada independente.
4. **Viabilidade do Tesseract TSV:** Testado com sucesso em `PL002-706.png`. O campo `left` de cada palavra fornece a coordenada geométrica exata do recuo de parágrafo, servindo como critério de desempate determinístico quando a pontuação do OCR for ambígua.

---

## 6. O Parser Corrigido e Regras Implementadas

Foi construído o módulo [`tools/indexing/deconcatenated_index_parser.py`](file:///homessddata/Projects/pdfocr/tools/indexing/deconcatenated_index_parser.py), incorporando:

1. **Parsing XML Semântico:** Utiliza `tools.ocr_xml_utils.parse_ocr_xml_page` para iterar apenas nos blocos de texto principal, ignorando cabeçalhos e notas marginais.
2. **Des-hifenização de Fim de Linha:** Integra a regra de `scripts/limpeza_ocr.py`:
   ```python
   RE_HYPHEN_LINEBREAK = re.compile(r"(?<=\w)-\s*\n\s*(?=\w)", re.UNICODE)
   ```
   Reconstituindo termos quebrados: `Alexan-\n dro` → `Alexandro`, `ὑφαι-\n ροῦνται` → `ὑφαιροῦνται`.
3. **Gramática Estendida Migne:**
   - Tomos romanos: `[IVXLCDM]+\s*,\s*`
   - Colunas com letras: `\d{1,4}\s*[A-F]?`
   - Terminadores: `ibid.`, `idem`, `passim`, `sqq.`, `adnot.`
4. **Grego Politônico Estendido (`\u1f00-\u1fff`):** Suporte total a espíritos, acentos e caracteres politônicos.
5. **Divisão Inline e Multiline:** Separa múltiplos verbetes na mesma linha quando há fechamento numérico (`\d+\.`) seguido de novo lema.
6. **Propagação e Herança de `ibid.` / `ibidem`:**
   Mantém um buffer de contexto rolante (`last_columns`, `last_tome`). Quando uma entrada remissiva traz `ibid.` sem coluna própria (ex.: `DAMIGERON, ibid.`), ela herda automaticamente as coordenadas da entrada imediatamente precedente.

---

## 7. Resultados do Dry-Run em Lote (15 Páginas)

Executado via [`tools/indexing/batch_inspect_deconcatenation.py`](file:///homessddata/Projects/pdfocr/tools/indexing/batch_inspect_deconcatenation.py) em modo **100% somente leitura**:

| Volume | Página | Tipo de Índice | Itens no Search Antigo | Novos Verbetes Extraídos | `ibid.` Resolvidos | Colunas Vinculadas |
| :--- | :---: | :--- | :---: | :---: | :---: | :---: |
| **PL002** | 704 | Autores / Escritores | 4 | **39** | 1 | 28 |
| **PL002** | 705 | Autores / Escritores | 14 | **87** | 2 | 70 |
| **PL002** | 706 | Filósofos / Médicos | 28 | **104** | 6 | 101 |
| **PG002** | 637 | *Index Graecitatis* | 262 | **170** | 2 | 166 |
| **PG002** | 638 | *Index Graecitatis* | 302 | **194** | 0 | 187 |
| **PG002** | 639 | *Index Graecitatis* | 248 | **157** | 0 | 151 |
| **PL010** | 472 | Analítico Teológico | 153 | **28** | 0 | 28 |
| **PL010** | 473 | Analítico Teológico | 128 | **52** | 2 | 50 |
| **PL010** | 500 | Analítico Teológico | 117 | **70** | 1 | 69 |
| **PL010** | 513 | Analítico Teológico | 122 | **89** | 0 | 66 |
| **PL077** | 688 | Índice Geral | 0 *(descartado antes)* | **9** *(resgatado)* | 0 | 4 |
| **PL077** | 689 | Índice Geral | 0 *(descartado antes)* | **35** *(resgatado)* | 0 | 19 |
| **PL077** | 690 | Índice Geral | 0 *(descartado antes)* | **6** *(resgatado)* | 0 | 5 |
| **PG110** | 664 | Crônica Mista | 395 | **89** | 0 | 89 |
| **PG110** | 665 | Crônica Mista | 368 | **98** | 0 | 98 |
| **TOTAL** | **15 págs** | — | **2.141** | **1.227** | **14** | **1.161** |

### Destaques dos Resultados:
- **Resgate de Verbetes Omitidos:** Em `PL002`, o número de verbetes aumentou de 46 para **230 entradas individuais**. Autores como *Damigeron*, *Dardanus*, *Nectabis* e *Typhon* recuperaram a coluna `747B` herdada de `Berenice`.
- **Eliminação de Inflação Artificial:** No `PG110` e `PL010`, onde cópias duplicadas do mesmo parágrafo inflavam a base, os verbetes foram consolidados em lemas concisos e limpos.
- **Recuperação de Páginas Descartadas:** Em `PL077` (páginas 688–690), o parser antigo não havia gerado nenhum item; o novo parser resgatou **50 verbetes válidos**.

---

## 8. Arquivos Criados na Sessão

- [`tools/indexing/deconcatenated_index_parser.py`](file:///homessddata/Projects/pdfocr/tools/indexing/deconcatenated_index_parser.py): Módulo do parser aprimorado com XML semântico, des-hifenização e herança de `ibid.`.
- [`tools/indexing/dry_run_deconcatenation.py`](file:///homessddata/Projects/pdfocr/tools/indexing/dry_run_deconcatenation.py): Script de auditoria pontual e comparativa.
- [`tools/indexing/batch_inspect_deconcatenation.py`](file:///homessddata/Projects/pdfocr/tools/indexing/batch_inspect_deconcatenation.py): Executor de inspeção em lote para volumes e páginas selecionados.
- [`docs/historico/2026/parser/index_deconcatenation_analysis_20261110.md`](file:///homessddata/Projects/pdfocr/docs/historico/2026/parser/index_deconcatenation_analysis_20261110.md): Este relatório de documentação da sessão.


---

## 8. Expansão Corpus-Wide: Multiprocessamento (20 Workers), Resolução ReDoS e Hierarquia de Seções

### 8.1. Detecção e Registro Hierárquico de Seções (`section`)
Implementamos no extrator a capacidade de identificar e rastrear o cabeçalho/divisão de seção como um estado contextual contínuo (`current_section`).
1. **Regras de Identificação:**
   - Títulos em caixa alta isolados sem referências numéricas (`AUCTORES VETERES`, `INDEX SCRIPTORUM`, `MAGORUM`, `DE DIS ET DEABUS`).
   - Divisões com algarismos romanos ou ordinais (`I. AUCTORES VETERES`, `LIBER I`, `PARS PRIOR`, `SECTIO I`, `DOMINICA XIV POST PENTECOSTEN`).
2. **Propagação Contextual:**
   - Não são gerados verbetes espúrios para o título.
   - Todo verbete subsequente recebe o atributo `entry.section = current_section`.
3. **Indexação e Busca:**
   - Tabela `items`: Nova coluna `section TEXT`.
   - Tabela `items_fts`: Adicionada coluna `section` indexada em unicode61.
   - Metadados: `metadata_json -> {"section": "..."}`.
   - **Exemplo de busca FTS5:**
     ```sql
     SELECT label, section, ref_raw FROM items_fts WHERE items_fts MATCH 'section:HISTORICORUM';
     -- Retorna: ALEXANDER Polyhistor, APPIO sive APION, ARISTEAS, BEROSUS...
     ```

### 8.2. Diagnóstico e Resolução Definitiva de ReDoS
Durante a execução em larga escala, listas densas de números (ex.: *Arcus argentei 78, 79, 80... 611* em `PL128`) causavam travamento no regex de cauda por backtracking catastrófico ($O(2^N)$ estados para $N$ números).
- **Correção Linear ($O(N)$):**
  - Substituição da regex aninhada por varredura determinística para frente (`REF_START_PAT`), identificando a transição exata entre as palavras do lema e os números de citação.
  - O processamento de todos os 2.854 verbetes de `PL128` caiu de minutos com travamento para apenas **0,13 segundos**.

### 8.3. Execução Corpus-Wide com Multiprocessamento (20 Workers)
O script [`tools/indexing/sanitized_search_consolidation.py`](file:///homessddata/Projects/pdfocr/tools/indexing/sanitized_search_consolidation.py) foi executado sobre **todos os 273 volumes** do catálogo consolidado utilizando um `multiprocessing.Pool` com **20 workers**.

#### Métricas Finais da Consolidação Geral (Pós-Ajustes Finos e Validação por Fac-símile):
| Métrica | Base Anterior (`search.sqlite`) | Base Sanitizada (`test_sanitized_20261110`) | Delta / Impacto |
| :--- | :--- | :--- | :--- |
| **Tempo de Execução (20 workers)** | — | **47,82 segundos** | Varredura de 394k verbetes em < 50s |
| **Volumes Processados** | 273 | 273 | 100% do corpus |
| **Verbetes de Entrada** | 394.340 | 394.340 | Ingestão segura (`mode=ro`) |
| **Megablocos Desconcatenados** | 0 (defeito) | **10.193 blocos** | **+33.123** verbetes individuais recuperados |
| **Clones Eliminados** | 0 (duplicatas) | **4.271 clones** colapsados | Agrupados em 2.759 lemas únicos |
| **Itens com Pontuação Inicial Espúria** | 649 | **1** | **Redução de 99,8%** |
| **Itens Suspeitos de Concatenação (`\d+\. [A-Z]`)** | 455 | **13** | **Redução de 97,1%** |
| **Megablocos Residuais (> 500 chars)** | 694 | **130** | **Redução de 81,3%** |
| **Itens de Ruído Numérico / Pontuação** | 9.423 | **0** | **100% de ruído isolado eliminado** |
| **Verbetes com Seção Atribuída** | 0 | **5.314 verbetes** | 146 seções distintas identificadas |
| **Links de Candidatos Preservados** | 928.906 | **792.594** | Candidatos agregados aos lemas limpos |
| **Total Final de Verbetes Limpos** | 394.340 | **344.276** | Base concisa, desduplicada e enriquecida |
| **Tamanho da Base** | 4,1 GB | **2,1 GB** | 49% mais compacta e otimizada |

---

## 9. Validação Cruzada: Inspeção de OCR XML e Fac-símiles Originais

Para certificar que as regras de corte respeitam rigorosamente a intenção editorial da Patrologia Migne, inspecionamos os arquivos fac-símiles de alta resolução (`.png`) e os blocos XML correspondentes:

### 9.1. Caso 1: `PG004` (página 551) — Separação de *Areopagiticarum* e *Aristoteles*
- **No Fac-símile (`PG004-551.png`):**
  - Linha 1: `Areopagus quid sit, 315. Areopagi commendatio, 115.`
  - Linha 2: `Areopagiticorum operum Vindiciæ, 57 et seqq.; 617 et seqq.`
  - Linha 3: `Ἀριστοτέλης quis dicebatur a Lacedæmoniis, 72.`
- **Defeito Antigo:** O parser antigo cortava no ponto e vírgula `;` de `57 et seqq.;`, engolindo `; 617 et seqq.` no verbete seguinte como `; 617 et seqq. Ἀριστοτέλης`.
- **Resultado Sanitizado:**
  - Verbete 1: `Areopagiticorum operum Vindiciæ` -> ref `57 et seqq.; 617 et seqq.`
  - Verbete 2: `Ἀριστοτέλης quis dicebatur a Lacedæmoniis` -> ref `72`
  - Perfeita correspondência visual e semântica com a impressão tipográfica.

### 9.2. Caso 2: `PG009` (página 842) — Parágrafo Denso de *Tatianus*
- **No Fac-símile (`PG009-842.png`):**
  - Migne agrupou em linhas contínuas vários verbetes curtos sobre Taciano:
    - `Tatiani Oratio ad Græcos a Clemente Alexandrino citata, 160.`
    - `Tatiani chronologia regum Argivorum, a Clemente Alexandrino citata, 110.`
    - `Ejus liber De perfectione secundum Servatorem, 255.`
    - `Tatianus Valentini discipulus fuit, 255.`
- **Defeito Antigo:** Unificou o bloco em uma única linha corrompida com `label = Tatiani Oratio... 160. Tatiani chronologia...`.
- **Resultado Sanitizado:** O gatilho inline com sensibilidade a conectivos (`Ejus`, `Tatianus`, etc.) desmembrou o bloco exatamente nas 4 entradas independentes, cada uma com seu número de página específico.

### 9.3. Caso 3: `PG079` (página 796) — Entradas com Letras de Zonas (`40, a.`, `502, a.`)
- **No Fac-símile:** As colunas possuem zonas A, B, C, D indicadas em minúsculas após vírgula (`40, a.`, `434, c.`).
- **Defeito Antigo:** O padrão anterior exigia maiúsculas sem vírgula (`40A`), engolindo a coluna inteira como um único texto de 2.107 caracteres.
- **Resultado Sanitizado:** A regra expandida `(?<=[a-f]\.)\s+(?=[A-Z])` e o suporte a zonas minúsculas quebraram o megabloco em todas as suas entradas individuais (`Tentatio tentationem... 40, a`, `Tentatio ubi præceptum... 502, a`, etc.).

