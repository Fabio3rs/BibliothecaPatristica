# Prova de conceito de parser de verbetes — PG069

Experimento offline de 2026-11-05, restrito aos arquivos físicos 740–744 de
PG069. Objetivo: testar se um parser com estado pode reconstruir unidades
textuais quebradas por mudanças de linha antes de montar consultas semânticas.
Não integra a pipeline, não importa registros e não resolve páginas de destino.

## Motivação e evidências

A [auditoria de proveniência](pg069_facsimile_provenance_review.md) identificou
que `Rachel formosa` e `typus Ecclesiæ ex gentibus collectæ, 123, 124, 130, 184.`
estão em registros separados, embora formem uma frase no OCR/fac-símile.
Isso prejudica a consulta temática. O mesmo problema ocorre em
`Data Racheli qui / significet, 137.`. Os números citados pertencem à convenção
editorial do índice; não são os sufixos dos arquivos físicos nem necessariamente
os números dos cabeçalhos Migne.

## Implementação

- CLI: `scripts/benchmark_index_entry_parser.py`.
- Parser e comparação: `tools/indexing/entry_parser_experiment.py`.
- Casos de desenvolvimento: `tests/fixtures/pg069_parser_checks.json`.
- Regressões: `tests/test_index_entry_parser_experiment.py`.

Reutiliza o reconhecimento de blocos XML de `scripts/scan_editorial_ocr.py`,
`page_files` de `tools/corpus_utils.py` e a apresentação sem hifens de quebra
de linha de `tools/ocr_xml_utils.py`. O parser trabalha no texto original para
preservar spans; a apresentação normalizada nunca substitui `entry_raw`.

Regex reconhece terminações candidatas de referências e remissões. O estado
acompanha bloco, parágrafo, seção e letra observada. Uma mudança de linha não
encerra automaticamente uma entrada. Cada unidade preserva o trecho literal,
offsets, linhas e hashes, além do span das referências. Ocorrências numéricas
repetidas, intervalos e qualificações permanecem literais em `references_raw`.
O resultado não é uma lista canônica de referências materiais individualizadas.

Reconhece a transição para `INDEX AD S. CYRILLI FRAGMENTA` no arquivo 744 e
fronteiras explícitas como `ORDO RERUM` e errata. A letra observada no XML é
apenas candidata: no arquivo 744, letras aparecem depois do texto a que parecem
pertencer. Não se utiliza `bbox` para reordenar ou recortar.

Começos como `Data`, `Provocat` e `Sepulta` recebem um vínculo de contexto
candidato à unidade anterior independente no mesmo parágrafo. Esse vínculo
não comprova hierarquia nem transfere referências. Trechos sem terminação
reconhecida são preservados como resíduos; não há junção automática entre
blocos ou páginas.

## Execução reproduzível

Da raiz do repositório, com um diretório de saída novo:

```bash
python scripts/benchmark_index_entry_parser.py \
  --pages 740-744 \
  --out data/index_entry_parser/pg069_poc_003
```

O perfil só aceita PG069/740–744. `--root`, `--db` e `--checks` permitem apontar
fontes alternativas. O banco padrão é `data/alphabetical_indices.db`, aberto
com `mode=ro` e `PRAGMA query_only=ON`. Não acessa nem modifica
`data/ocr_versions.db`; a investigação histórica dele está na auditoria acima.
Não chama APIs ou modelos. O comando recusa sobrescrever um diretório existente.

Artefatos: `config.json`, `pages.json`, `diff.json`, `checks.json`, `summary.json`
e `report.md`. A configuração registra o hash do módulo; os resultados registram
arquivos, hashes do OCR e spans. O diff compara literais e origem, sem usar os
destinos existentes para guiar o parser. Toda proposta mantém
`application_supported=false` e `import_ready=false`.

## Resultado observado

Execução de referência: `data/index_entry_parser/pg069_poc_002/`.

| Arquivo físico | Unidades candidatas | Resíduos |
| --- | ---: | ---: |
| 740 | 154 | 1 |
| 741 | 176 | 3 |
| 742 | 180 | 2 |
| 743 | 165 | 1 |
| 744 | 110 | 2 |
| Total | 785 | 9 |

São 781 grupos de referências materiais e 4 unidades com remissões. Nos
**10 trechos selecionados para desenvolvimento**, houve 10/10 segmentações
exatas e 10/10 atribuições do grupo literal de referências. Um baseline
diagnóstico que aplica o mesmo reconhecedor a cada linha isolada preservou
a unidade completa em 5/10. Esse baseline não representa uma execução da
pipeline antiga.

Os casos foram escolhidos a partir da inspeção de fac-símile pelo assistente;
não constituem avaliação independente nem gold revisado por um especialista.
Não se estimou precisão/recall do conjunto de 785 unidades. Cobertura sintática
é a fração dos caracteres elegíveis consumidos pelo parser e **não** mede
segmentação correta. Blocos não pertencentes ao corpo e marcação não suportada
não entram nesse denominador.

| Comparação com registros atuais | Quantidade |
| --- | ---: |
| Concordância literal com um registro | 269 |
| Candidato a recomposição de 2–4 registros consecutivos | 87 |
| Mais de uma possibilidade de recomposição | 2 |
| Ambiguidade detectada no parser | 20 |
| Sem alinhamento literal | 407 |

Os 87 candidatos não são 87 reparos comprovados. Os 407 sem alinhamento também
não são automaticamente novas entradas: podem envolver diferenças de OCR,
segmentação, pontuação ou agrupamentos fora da janela comparada.

Exemplos auditáveis:

- `Rachel formosa ... collectæ`: recompõe `PG069:entry:01:0809` e `0810`,
  preservando `123, 124, 130, 184` e a letra observada R. O banco apresenta S;
  o diff sinaliza a divergência sem corrigir o registro.
- `Data Racheli qui significet, 137.`: recompõe `0651` e `0652`, com contexto
  apenas candidato de Mandragora.
- `Rachel in partu Benjamin est mortua, 138.`: o original mantém `Benja-\nmin`;
  somente a apresentação une a palavra.
- `Templum ... 177 / Tempus ... 78.`: a falta de ponto depois de 177 faz o
  reconhecedor consumir duas entradas. O número anterior à terminação gera
  `parser_ambiguity_requires_review`, mesmo havendo correspondência com dois
  registros antigos. Não é oferecido como candidato de recomposição.
- `precarentur spectantes orientem. Baptismus ...`: há continuação de outro
  bloco seguida de nova entrada. O início em minúscula sinaliza revisão;
  o parser não determina sozinho a separação.
- `Vide Chri- / stus.`: a remissão pode atravessar uma linha sem incorporar
  as referências da entrada `Pastores` que vem em seguida.

A execução `pg069_poc_001` é preliminar: ainda classificava algumas dessas
ambiguidades como recomposições. Usar `pg069_poc_002` para avaliar o protótipo.

## Testes e próximos passos

```bash
python -m pytest tests/test_index_entry_parser_experiment.py -q
```

Resultado: **18 testes passaram**, cobrindo spans, quebras de linha, remissões,
repetições, intervalos, contexto, resíduos, mudança de seção, fronteira interna,
ambiguidade por falta de pontuação e comparação SQLite sem escrita.

É viável usar este parser como uma etapa de reconstrução textual e geração de
pendências para este formato. Antes de aplicar reparos, revisar uma amostra
independente dos 87 candidatos e os limites entre blocos, recuperar cabeçalhos
e contexto sem confiar na ordem das letras no XML e preparar propostas com
evidências por ocorrência. A localização editorial continua sendo outra etapa.

Não generalizar esta gramática para PG110 (`página, linha`, namespace Leo),
PL010 (tomos/Verona), índices bíblicos ou tabelas de concordância. Cada família
exige um perfil e testes próprios; reconhecer uma sequência numérica não prova
o significado de seus elementos.
