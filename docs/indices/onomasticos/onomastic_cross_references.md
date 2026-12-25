# Remissões onomásticas dentro de uma seção

Experimento de 2026-11-07, limitado ao índice III de autores de PL218.
O localizador `tools/indexing/onomastic_cross_references.py` não altera o OCR,
a extração, o catálogo principal ou o catálogo experimental. Escreve um overlay
aditivo separado com os candidatos físicos já associados aos nomes de destino.

## Gramática e evidência

1. Releitura dos spans literais de nome e referência das 2.417 ocorrências da
   seção. Edições fora desses spans não bloqueiam a consulta por hash. O helper
   existente permite reposicionamento único de um par literal inalterado.
2. Reconhece `vide NOME`, `vide supra NOME`, listas separadas por vírgula e
   qualificadores `an. 1299` / `ad an. 990`. `supra` restringe ao material anterior
   na mesma seção. O ano exige a evidência biográfica explícita da entrada-alvo.
3. Expande o campo `textual_cross_reference` até o final da referência literal,
   porque o parser original interrompe esse campo em uma quebra de linha.
   `Fortu-\n natus` torna-se `Fortunatus` apenas na chave de busca; os dois trechos
   originais e seus spans permanecem intactos. Não se inventam letras ou números.
4. Normaliza caixa, diacríticos e ligaturas; aceita `Joan.` / `Joann.` como
   abreviações de `Joannes` e uma projeção sem o alias entre parênteses, por
   exemplo `Sylvester II (Gerbertus) papa`. Não faz fuzzy, aproximações de edição
   ou troca genérica entre nomes parecidos. `Leo` não corresponde a `Leonardus`.
5. Busca nomes completos normalizados ou prefixos de tokens completos, na
   **mesma seção**. Homônimos permanecem alternativas. Tokens do proprietário
   original compartilhados com o destinatário aumentam a prioridade, mas não
   eliminam candidatos nem certificam identidade.
6. Herda os arquivos existentes dos destinatários, preservando integralmente
   a evidência original e acrescentando a cadeia de remissões. Cadeias têm
   limite de oito passos e detecção de ciclos. Candidatos já criados por esta
   mesma regra não são usados como novas âncoras, evitando autoalimentação.
7. Não propaga proprietários com sinais delimitados de concatenação: numeração
   romana seguida de quebra de linha e novo nome, ou uma remissão `videsis.`
   seguida de outro proprietário. A ocorrência fica na fila de extração.
8. `vide CXC, 1459` é numérico; não é convertido em nome. Deve ser tratado pelo
   localizador tomo/coluna existente.

Scores são prioridades de evidências, não probabilidades: teto .82 para nome
completo na projeção normalizada, .74 para prefixo único, .67 para prefixo
ambíguo com tokens adicionais compartilhados, .45 para prefixo ambíguo sem esse
apoio. O score não supera o do arquivo herdado; cadeias perdem 10% por passo
adicional. Todos os arquivos são candidatos, com `certified=false` e
`passage_verified=false`. A prioridade pode continuar baixa quando a própria
âncora física é fraca.

## Medição executada

Saída final: `data/index_catalog/onomastic_vide_20261107_004/`.

| Medida | Quantidade |
|---|---:|
| Entradas da seção relidas | 2.417 |
| Ocorrências literais rejeitadas por alteração | 0 |
| Remissões detectadas pelo extrator | 78 |
| Remissões ganhando algum arquivo candidato | 57 |
| Novos vínculos registro–arquivo no overlay | 830 |
| Ganho por nome completo na projeção normalizada | 3 registros |
| Ganho por prefixo com uma entrada compatível | 22 registros |
| Ganho por prefixo com múltiplas entradas compatíveis | 32 registros |
| Remissões sem novos destinos por esta regra | 21 |

Conferência SQL adicional: os 57 registros não tinham **qualquer** candidato
antes desta execução, inclusive candidato não navegável. São 830 pares novos.

As 32 consultas amplas conservam homônimos, podendo gerar dezenas de destinos.
O máximo é **104 arquivos** nas remissões `Moschus → Joannes` e
`Belmeis (Joannes de) → Joannes`; `Hugo` chega a 61 e `Petrus` a 58.
Esses casos ainda não constituem uma peneira de top20 validada.
Não interpretar os 830 vínculos como 830 acertos: são alternativas de navegação
com procedência. Nome completo na projeção normalizada também não constitui
identificação histórica certificada.

Os 21 casos restantes são: 13 nomes sem correspondência literal; quatro nomes
encontrados, porém sem arquivo físico herdável; duas remissões numéricas;
um proprietário de origem concatenado e um proprietário de destino concatenado.
Esse denominador pertence às **remissões**, não à pendência global: duas delas
já contêm referências numéricas, cujo estado é independente desta busca.

Exemplos recuperados:

- `Sextus Pompeius Festus — vide Festus` → `Festus (Sext. Pomp.)` → PL095/808.
- `Gerbertus — vide Sylvester II papa` → `Sylvester II (Gerbertus) papa`.
- `Honorius Venantius Clem. Fortunatus — Vide Fortu-\n natus` →
  `Fortunatus Ven. Pictaviensis episc.`; preservadas as alternativas físicas.
- `Smera ... — vide Joannes ad an. 990` usa a abreviação `Joan.` e o ano literal.

## Conferência visual e negativo importante

Examinado `teste/PL218/images/PL218-111.png`, coluna direita, editorial154.
O fac-símile mostra linhas distintas para `Isidorus Mercator, auctor incertus,
CXXX.` e `Iso, monachus ... CXXI, 779`. A extração atual juntou ambos no
proprietário `Isidorus Mercator ... CX.X.\n Iso, monachus ...`. Herdar seu destino
para `Pseudo-Isidorus` enviaria a referência de Iso ao nome errado.
A regra registra `target_owner_segmentation_suspect` e conserva o item pendente.
Não foi feita correção do OCR ou exceção nominal codificada.

A mesma imagem comprova o uso de `Joan.` ao lado de `Joannes`, inclusive a linha
`Joan. Smera Polovecius ... 990`, fundamento da expansão abreviativa. Essa inspeção
não é uma amostra humana independente nem estima precisão de todos os links.

## Reprodução e incorporação opcional

```bash
.venv/bin/python scripts/recover_onomastic_cross_references.py \
  --extraction data/index_catalog/pl218_authors_20261107_001/supplement/search.sqlite \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/onomastic_vide_NEW
```

Aceita `--section`; a gramática atual foi estudada nesta seção de autores e não
deve ser aplicada a outras famílias sem conferir a convenção editorial.
Saídas: `relations.sqlite` (WAL), `results.jsonl`, `summary.json`, `report.md`.
A tabela `candidates` já exclui vínculos presentes no catálogo e é compatível
com `consolidate_index_search.py merge-relations`; **esta campanha não integrou
nenhum registro**. `relations` preserva também pendências, nomes alternativos e
motivos. Não precisa de inferência, embeddings ou acesso à rede.

Duas execuções produziram o mesmo hash lógico:
`244171d2e07e9a28377c9c30ce0b765bb3b3bf3aee76e96fe2d9fe86a538342e`.
A saída depende explicitamente do catálogo de candidatos usado como entrada;
um catálogo atualizado pode fornecer destinos adicionais. A comparação de
idempotência deve conservar esse snapshot lógico ou comparar o delta esperado.

31 testes focados passaram, sendo 14 desta regra. Incluem homônimos, ciclos,
seção alheia, ano e direção, truncamentos, concatenação, conservação de evidência,
prioridade de nomes completos, readonly e reprodução determinística.

```bash
.venv/bin/python -m pytest -q tests/test_onomastic_cross_references.py \
  tests/test_pl_corpus_author_targets.py tests/test_pl_corpus_neighbor_targets.py
```
