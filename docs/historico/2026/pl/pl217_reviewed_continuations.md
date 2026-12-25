# PL217: continuações conferidas no fac-símile

Rodada de 2026-11-05. Foram examinadas as imagens integrais das páginas físicas
593, 596, 597 e 600, sem utilizar os bbox estimados pelo OCR. As 13 propostas da
rodada anterior foram revistas pelo assistente; não são gold humano nem uma
amostra independente para medir precisão/recall.

## Evidências e decisões

`data/index_entry_parser/pl217_continuation_visual_001/reviews.json` registra cada
proposta com spans e literais originais, hashes do arquivo e da imagem, posição
descrita na coluna, revisor e estados separados de layout e leitura numérica.

| Página física | Propostas | Incorporadas ao staging | Pendentes |
|---|---:|---:|---:|
| 593 | 5 | 4 | 1 |
| 596 | 4 | 4 | 0 |
| 597 | 1 | 1 | 0 |
| 600 | 3 | 2 | 1 |

As 11 incorporações mantêm o texto original, inclusive quebras de linha. Não
reescrevem o OCR, não certificam integralmente o lema e não localizam destinos.

Casos que continuam pendentes:

- **PL217/593, Insinuante venerabili**: o OCR atual transcreve `154`; a inspeção
  da imagem indica `134`. A continuação pertence à entrada, mas o número diverge.
  A proposta de leitura visual fica separada, sem substituição automática.
- **PL217/600, Ut non solum**: o vínculo é visível, mas o primeiro algarismo
  permanece incerto nesta revisão. OCR atual e versão 618592 trazem `32`;
  versões 509235 e 1116101 trazem `52`; cache Tesseract traz `3a`. Não se escolheu
  uma leitura por maioria.

PL217/600 contém a continuação do índice acima do título interno `ORDO RERUM`.
A conferência visual preserva esse limite; o cabeçalho superior não encerra
antecipadamente as entradas do índice.

## Versões OCR

`scripts/audit_index_ocr_variants.py` abriu `data/ocr_versions.db` e
`data/tesseract.db` somente leitura. Foram encontradas 15 versões: 11 com hash
da mesma imagem e texto íntegro, quatro excluídas por divergência de hash.
As quatro páginas também têm cache Tesseract por hash exato da imagem.

Artefatos: `data/index_entry_parser/pl217_continuation_ocr_001/`. Snapshots do
cache têm conteúdo textual, apesar da extensão `.json` usada pelo exportador;
foram lidos como texto, sem presumir JSON. As 1.029 diferenças entre versões,
546 envolvendo números, não equivalem a erros comprovados.

## Implementação

- `tools/indexing/continuation_reviews.py`: manifesto versionado
  `index-continuation-reviews-v1`; valida fonte, proposta exata, evidência visual
  e hash da imagem. Rejeita revisões duplicadas, desatualizadas ou fora dos limites.
- `tools/indexing/entry_parser_literal_rows.py`, versão `literal-index-rows-v5`:
  aceita revisões opcionais e incorpora somente propostas cujo layout é apoiado
  e cuja leitura de referência coincide com o OCR. Sem revisão explícita,
  continua apenas propondo as ligações.
- `scripts/reextract_regional_rows.py`: nova opção `--continuation-reviews`;
  arquivo de revisão copiado para a execução, hash incluído no fingerprint,
  evidência preservada nos registros do banco experimental.

`applied=true` nas propostas significa exclusivamente incorporada à extração
experimental. Não significa alteração do corpus ou do banco principal. A
qualidade global continua não certificada, `import_ready=false`; a atribuição
local revista é registrada separadamente de edição, paginação e destino.

## Execução e resultado

```bash
python scripts/reextract_regional_rows.py \
  --volume PL217 \
  --recovery data/index_entry_parser/orphan_recovery_all_004 \
  --baseline-db data/index_entry_parser/epistle_variants_v4.sqlite \
  --baseline-run 5cf7dc035f8947869a1619698452839c \
  --continuation-reviews data/index_entry_parser/pl217_continuation_visual_001/reviews.json \
  --experiment-db data/index_entry_parser/pl217_reviewed_continuations.sqlite \
  --workers 20 \
  --out data/index_entry_parser/pl217_reviewed_continuations_proxima
```

Execução final: `d4f73e3ce8524c6eac4c20067e5ebb0a`, artefatos em
`data/index_entry_parser/pl217_reviewed_continuations_002/`.

| Medida nas 13 páginas de PL217 | Antes | Depois |
|---|---:|---:|
| Unidades candidatas | 3.000 | 3.011 |
| Caracteres residuais não brancos | 714 | 365 |
| Tokens numéricos residuais | 47 | 31 |
| Registros residuais | 44 | 22 |

As 3.000 entradas anteriores mantêm spans, literais e atribuição; nenhuma
remoção, mudança material ou sobreposição de consumo. Não houve nova varredura
dos demais volumes. Nenhuma API e nenhuma alteração dos bancos de origem.

158 testes passaram, incluindo aplicação opcional, números divergentes,
evidência ausente, hash de imagem alterado, fonte alterada, regiões distintas,
duplicação de revisão, preservação do banco de origem e persistência da revisão
no banco experimental.

Próximo alvo: os grupos concatenados e as continuações de PG046/635. Em PL217
restam também resíduos fora destas 13 propostas, incluindo números deslocados
em 588–589 e abreviações/fragmentos que ainda exigem revisão.
