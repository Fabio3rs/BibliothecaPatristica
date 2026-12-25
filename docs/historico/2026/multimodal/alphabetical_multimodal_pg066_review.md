# PG066/903–904: reparos e replay offline — 2026-11-03

Fonte paga: `data/index_reextraction/next_PG066_001`.
Resultado corrigido: `data/index_reextraction/next_PG066_audit_002/audit.json`.
As duas respostas originais e o banco principal foram preservados. O replay
realizou **zero chamadas HTTP e zero alterações no DB**.

## Causas e correções

### PG066/903: duas ocorrências de 58 na mesma linha

O OCR contém:

```
Paulus Erythritæ, 55, 58. Ejusdem et Dioscori Dardanitæ controversia, 58.
```

O alinhador restringia cada referência ao span do verbete correspondente e
identificava corretamente as duas ocorrências. Ao serializar a evidência, porém,
preservava apenas o ID da linha e a citação `58`. O validador reencontrava duas
ocorrências na linha inteira e rejeitava a evidência.

Agora o Python preserva `ocr_char_start` e `ocr_char_end` na evidência interna.
O validador verifica limites das linhas, correspondência literal, bordas de tokens
e pertencimento ao verbete. Reutilizar a mesma ocorrência continua sendo erro;
um offset válido de outro verbete também não é aceito.

Os campos são opcionais no schema interno de staging, compatíveis com evidências
antigas. **Não foram adicionados ao schema enviado à LLM**. A resposta v2 e o
prompt permanecem iguais; o modelo não calcula offsets.

### PG066/904: listas literais sem campos de página

O modelo produziu objetos como:

```
ref_raw = "17, 21, 22, 39, 49, 88"
kind = "editorial_page"
page_start = null
```

O staging deixava `page_ref_raw` vazio e o contrato canônico recusava 194 dos 195
objetos. Isso não significava 194 arquivos físicos ausentes.

Foi adicionado parsing mecânico para leituras já classificadas como página pelo
modelo, com campos numéricos vazios, sem alternativas e sem convenção local de
página/linha concorrente. O parser:

- preserva cada ocorrência impressa, inclusive números repetidos;
- preenche a página a partir do literal ancorado;
- separa listas delimitadas por vírgula ou ponto e vírgula;
- conserva `bis`, `ter`, `quater`, `quinquies`, `sexies` e `passim` no literal,
  sem expandir esses qualificadores;
- recusa intervalos, `ibid.`, notações mistas, interpretações parcialmente
  preenchidas e listas em contexto explicitamente declarado como página/linha;
- registra o objeto original, sua evidência e as ordens derivadas em
  `alignment.json/mechanical_annotations`.

O parser implementa a interpretação declarada pelo modelo; não prova que essa
classificação editorial esteja correta. A revisão editorial e a localização
de destinos continuam separadas.

### Log do terminal

Uma única mensagem canônica continha 194 linhas, portanto limitar o array de
erros não reduzia o texto. O terminal agora exibe até três linhas, com comprimento
limitado e `error_preview_truncated=true` quando necessário. Os erros completos
permanecem em `result.json` e `canonical_report.json`.

## Resultado

| Página física | Entradas ancoradas | Referências estruturadas | Estado após replay |
|---|---:|---:|---|
| 903 | 77 | 110 | partial_extraction |
| 904 | 175 | 514 | partial_extraction |

Ambas passam pela validação do DTO e do payload canônico, com
`import_ready=false`. O aumento de 195 para 514 objetos na página 904 resulta
da separação das listas existentes, não de novas leituras do modelo.

Pendências preservadas:

- **903:** cinco ocorrências de âncora ambígua, duas não encontradas, cinco
  continuações, 17 registros de revisão e 58 linhas com resíduos alfanuméricos.
- **904:** cinco ocorrências de âncora ambígua, uma não encontrada, uma
  continuação, 13 registros de revisão, quatro alertas numéricos e 23 linhas
  com resíduos alfanuméricos.

Esses indicadores não são contagens independentes de erros nem de entradas
omitidas: um mesmo trecho pode gerar mais de um alerta. A cobertura visual ainda
não foi certificada. Não importar como substituição completa do volume.

## Verificação e próximos passos

**209 testes passaram**, incluindo HTTP simulado em loopback no Native Lab MCP.
As regressões cobrem duas entradas na mesma linha, offsets adulterados, números
repetidos, preservação de modificadores, recusa de notações ambíguas, regras
página/linha e resumo limitado no terminal.

Não repetir a inferência paga dessas páginas. O próximo passo é revisar os
resíduos e continuações em artefatos locais; inferência dirigida somente para
leituras que não puderem ser recuperadas mecanicamente.

Para repetir a auditoria após outra alteração de código, usar uma saída nova:

```bash
python scripts/audit_multimodal_reextraction.py \
  --run data/index_reextraction/next_PG066_001 \
  --out data/index_reextraction/next_PG066_audit_003
```

`--resume` no executor de inferência não substitui esse replay: alterações de
código mudam o fingerprint e podem disparar novas chamadas pagas.
