# Cobertura da execução e recuperação de fontes

Execução local em 2026-11-05, sem inferência. Saída principal:
`data/index_entry_parser/coverage_completion_001/`.

## População e funil

Esta campanha cobre **as 480 páginas da auditoria**, pertencentes às 48 partes
representadas na população comparável. Não são todas as páginas dessas partes
nem uma nova varredura dos 407 volumes. Os envelopes regionais continuam sendo
candidatos, sem certificação de completude do impresso.

| Estado de execução | Antes | Depois |
|---|---:|---:|
| Processada com candidatos | 282 | 442 |
| Processada sem candidatos | 7 | 36 |
| Sem resultado do parser | 191 | 0 |
| Abstenção explícita por perfil não suportado | 0 | 1 |
| Fonte alterada, comparação bloqueada | 0 | 1 |
| Total selecionado | 480 | 480 |

Das 191 páginas sem resultado, 190 receberam uma tentativa do parser genérico
existente, com filtros conservadores; 161 produziram candidatos e 29 não.
PL178/950 tem região `author_index` e ficou com abstenção explícita. O OCR contém
um catálogo alfabético de autores/obras, seguido por `ORDO RERUM`, com cabeçalho
antecipando a transição: requer gramática e limites próprios, não aplicação
indiscriminada do perfil analítico. PG046/637 foi bloqueada por hash diferente
depois da correção humana do OCR.

`execution_inventory.jsonl` contém uma linha por arquivo, estado anterior/final,
motivo, tentativa de parser, quantidade de candidatos e problemas conhecidos da
fonte. Não há página silenciosamente omitida. `processed_without_candidates`
não significa ausência de índice. Os alertas de fonte permanecem independentes
do sucesso da execução.

## Reuso de gramáticas e resultados

`--fill-missing` complementa a campanha anterior. Mantém os resultados antigos,
prioriza propostas da gramática especializada e usa
`entry_parser_experiment.parse_page(..., profile='generic-literal-experimental')`
somente nas páginas sem resultado prévio.

Cada candidato precisa ficar integralmente dentro de um único envelope de índice
e de um trecho residual, sem sobreposição com propostas especializadas. Alertas
do parser sobre números no proprietário, namespace não suportado, continuação
inicial ou localizador interno causam abstenção. Números e qualificadores não são
normalizados. A cadeia `ibid.` continua literal, sem resolução automática.
Qualificadores e possíveis letras de subdivisão deixados após o término do
candidato também impedem sua aceitação. Os motivos rejeitados ficam por página.

Um candidato é cláusula literal ou remissão, não necessariamente um verbete
independente. A grafa original e os spans são preservados. Remissões não ganham
referências materiais artificiais. Edição/paginação, hierarquia e destinos
permanecem sem interpretação automática.

| Medida | Campanha anterior `_002` | Com preenchimento |
|---|---:|---:|
| Unidades adicionais sobre a auditoria histórica | 858 | 10.989 |
| Cláusulas/grupos de referência adicionais | 4.016 | 14.032 |
| Caracteres residuais antes, mesma população | 1.520.650 | 1.520.650 |
| Caracteres residuais depois | 1.369.841 | 887.643 |
| Caracteres novamente estruturados | 150.809 | 633.007 |

O ganho incremental sobre a campanha anterior é **10.131 unidades candidatas e
482.198 caracteres**. A redução total do resíduo comparável é **41,6%**, sem
certificar segmentação ou qualidade da fonte. A nova saída inclui as propostas
anteriores; não somar os resultados das duas pastas.

Na população de fontes inalteradas, o material consumido por candidatos passou
de 1.512.662 a 2.145.669 caracteres não brancos. O denominador continua sendo o
OCR conhecido nos envelopes da auditoria; texto ausente do OCR não entra nessa
conta. Segmentação conferida visualmente em toda a população: **não medida**.

Maiores volumes em ganho de caracteres sobre a auditoria histórica:
PG033 128.792; PL079 87.152; PG157 81.358; PL003 78.803; PG030 54.707;
PL101 45.792. Não são contagens de verbetes certificados.

## Versões alternativas: três páginas com defeitos conhecidos

Foram consultados `ocr_versions.db` e `tesseract.db` em modo somente leitura,
reutilizando `audit_index_ocr_variants.py`. Os resultados estão nas pastas:

- `source_recovery_PG122_773_001`: cinco versões, quatro comparáveis pela mesma
  imagem; nenhuma ocorrência no cache Tesseract separado, mas versões Tesseract
  presentes em `ocr_versions.db`.
- `source_recovery_PL101_728_001`: cinco versões, quatro comparáveis; um snapshot
  no cache Tesseract.
- `source_recovery_PL003_821_001`: sete versões, todas comparáveis; um snapshot
  no cache Tesseract.

No total: 17 versões, 15 comparáveis, duas excluídas por hash; 2.115 divergências,
772 com diferenças numéricas. Essas divergências não são 2.115 erros nem versões
independentes: podem incluir repetições, variações legítimas e leituras piores.

Resultados pontuais:

| Página | Evidência alternativa disponível |
|---|---|
| PG122/773 | Tesseract da mesma imagem preserva Dacibyza, Dadamus e Dalassenus; versão anterior também preserva Dalassenus |
| PL101/728 | Tesseract e versões anteriores preservam `Æthiopia quid significat in Scriptura, I, 766.` |
| PL003/821 | Seis alternativas comparáveis possuem uma ocorrência da âncora `nec dare potuerunt`, contra duas no OCR atual |

Os números das alternativas podem estar corrompidos: por exemplo, uma leitura
de Dacibyza traz `1` em vez de romano `I`, e a passagem de Decii apresenta versões
divergentes. Encontrar um nome não certifica o verbete inteiro, todos os onze
inícios omitidos, nem a posição de inserção no OCR atual.

`source_recovery_evidence_001/evidence.jsonl` registra 36 comparações de âncoras
associadas aos problemas conhecidos. Há 13 pares com âncora ausente do atual e
presente na alternativa e seis com menor contagem na alternativa. Não são 13
entradas distintas. Todos têm spans, hashes, contexto, versão, engine e hash da
imagem; nenhuma correção foi aplicada. A nota marginal inventada de PL003/821
permanece pendente, sem âncora confiável para busca automática.

## Comandos

```bash
python scripts/recover_audited_index_residuals.py \
  --audit data/index_entry_parser/conservation_audit_003 \
  --fill-missing --workers 20 --seed 73 \
  --out data/index_entry_parser/coverage_completion_proxima

python scripts/propose_index_source_recovery.py \
  --variant-audit data/index_entry_parser/source_recovery_PG122_773_001 \
  --variant-audit data/index_entry_parser/source_recovery_PL101_728_001 \
  --variant-audit data/index_entry_parser/source_recovery_PL003_821_001 \
  --out data/index_entry_parser/source_recovery_evidence_proxima
```

Usar pastas novas. O registro de problemas é carregado pela CLI de recuperação;
`--source-issues` permite selecionar outro. `search_anchors` no registro serve
para busca em OCR alternativo, não é transcrição completa de regiões ausentes.
Os artefatos históricos permanecem intactos, com os hashes de suas configurações.

## Validação e limites

168 testes passaram: cobertura/abstenção explícita, fronteiras, prevenção de
sobreposição, qualificadores, fontes alteradas, hashes de imagem/texto,
normalização de ligaduras sem perda de spans e suítes anteriores de recuperação,
continuidade, segmentação e conservação. O novo SQLite WAL contém 480 registros
de página, 10.989 unidades propostas e 14.032 cláusulas; passou `quick_check` e
`foreign_key_check`. Zero violações dos invariantes mecânicos; não é ausência
comprovada de regressões editoriais.

Permanecem três trabalhos distintos: revisar/consolidar a extração por ocorrência;
recuperar as leituras omissas usando as alternativas e evidência visual; e expandir
o inventário de execução para os envelopes regionais fora desta auditoria.
