# Candidatos página/linha com série paralela em PG110

Implementação: `tools/indexing/page_line_candidates.py`, gramática
`page-line-candidates-v2`. Produz candidatos para busca, sem escrever nos OCRs ou
nos bancos de origem. O chamador deve habilitar o parser por perfil de seção.

## Origem da convenção

OCR: [PG110/660](../../../../teste/PG110/text/fc71e7ab-8ea5-4e9a-9197-0d4e455a3fb6-660.txt),
nota após `ΓΛΩΣΣΑΡΙΟΝ`, linhas 243–245. [Fac-símile](../../../../teste/PG110/images/PG110-660.png)
conferido nesta implementação (2026-11-06), incluindo o aviso e os exemplos no
rodapé. A nota diz que o primeiro número indica a página da edição Petropolitana
e o segundo a linha **daquela edição**, que não corresponde às linhas presentes.

O exemplo impresso `ἀλλάγιον 791, 8, Leo 282, 17, 806, 10, 14, Leo 294, 12, 15`
confirma que há várias linhas de uma página e alternância entre séries. Não se
pode interpretar todos os números como páginas. `Leo` identifica uma série
paralela, mas este módulo não cria seu mapa físico nem a equipara à Petropolitana.

A mesma imagem tem uma seção anterior de nomes com listas simples de páginas.
Portanto, aplicar página/linha à imagem 660 inteira seria incorreto. O perfil já
existente limita o glossário aos arquivos físicos 661–665; a parte inferior de
660 só pode ser incorporada com fronteira regional depois do aviso.

## API e algoritmo

`detect_page_line_convention(text)` exige a declaração textual página/linha;
não decide pelo ID do volume nem apenas pelo aspecto dos números.

`interpret_page_line_entry(entry, default_series='petropolitana', line_ceiling=99)`
recebe `entry_raw`, `char_start`, `entry_type` e flags do parser anterior. Retorna:

- `interpreted_references`: número editorial, série, linhas literais, spans do
  localizador/página/linhas, papel do candidato e incertezas;
- `reference_runs`: trechos numéricos literais preservados;
- `query_text`, versão da gramática e flags de entrada preservadas;
- `import_ready=false`: a extração pode alimentar busca, mas não é certificação.

O scanner reconhece sequências numéricas com vírgula, ponto, ponto e vírgula,
travessão, `Leo` e `Nota`; palavras encerram uma sequência numérica. O primeiro
par é interpretado como página/linha sob a convenção da seção. `Nota` permite
preservar página sem linha. Intervalos conservam seus extremos e não expandem
arbitrariamente páginas intermediárias.

O limiar 99 apenas ordena interpretações: números pequenos adicionais são
propostos como linhas e carregam `line_grouping_by_numeric_scale`. Um par de
números pequenos também gera a alternativa `alternative_page_line_grouping`.
Não há afirmação de que o impresso possui um máximo de 99 linhas. Números altos
na posição de linha permanecem com advertência.

Após `Leo`, um novo par sem marcador mantém alternativas Petropolitana e Leo;
estas possuem o mesmo span e `candidate_role=alternative_namespace`. Não são
novas ocorrências impressas e não devem ser contadas como referências extras.
A série não é herdada para outra entrada ou através de prosa.

Cada referência inclui `owner_raw`, `owner_span` e `query_text` local. Isso é
importante para entradas antigas concatenadas: em `(διμοιρία Leo 99, 13).
διοικέω 563, 19, 29, 771, 16, Leo 257, 3.`, a busca do segundo grupo usa
`διοικέω`, não o primeiro lema. O texto local pode ser sublema ou variante; não
se afirma uma hierarquia completa. O localizador deve preferir o `query_text`
da referência ao texto global quando disponível.

## Medição limitada e testes

Reaplicação em memória aos candidatos do perfil genérico atual, com todos os
spans conferidos contra os OCRs físicos 662 e 664:

| Arquivo | Unidades antigas | Interpretáveis pela gramática simples | Pela nova gramática | Grupos primários | Alternativas de namespace | Alternativas de agrupamento |
|---|---:|---:|---:|---:|---:|---:|
| 662 | 93 | 33 | 91 | 332 | 40 | 2 |
| 664 | 86 | 37 | 85 | 321 | 68 | 5 |

Isso mede aproveitamento sintático de unidades existentes, não recall de todos
os verbetes impressos, nem precisão dos destinos. A entrada original pode reunir
vários verbetes. Não foi feito novo OCR ou inferência.

```bash
.venv/bin/python -m pytest -q tests/test_page_line_candidates.py
```

19 testes passaram: página/linha, várias linhas, namespaces paralelos, números
pequenos ambíguos, `Nota`, parênteses, intervalos, rejeição de não-localizadores,
spans reais e proprietários locais em entradas concatenadas.

## Revisão da campanha global e correções v2

A auditoria das 1.480 referências v1 da campanha
`global_targets_20261106_003/volumes/PG110` conferiu todos os hashes e spans de
referência, proprietário, página e linhas. Eram 263 grupos de cinco fontes,
com 530 referências contendo arquivos candidatos. Estes números descrevem a
saída anterior à revisão v2, não devem ser somados à reexecução.

O fac-símile [PG110/663](../../../../teste/PG110/images/PG110-663.png) foi conferido
visualmente para dois casos: `μάγγανον … 879, 900, 17` e
`κόμης … 725, 8, Leo 232, 734, 4`. As sequências estão assim impressas. A v1
conservava 900 e 734 como linhas altas, perdendo alternativas úteis de página.
A v2 mantém aquela leitura e acrescenta página 900/linha 17 e página 734/linha 4
com `high_line_or_new_page`; após Leo conserva ambas as séries. Quando não
existe uma linha posterior, a alternativa fica sem linha, sem inventá-la.

`owner_contains_unparsed_numbers` sinaliza proprietários com números residuais,
como `κορωνᾶς … 223. κορμίν corpus`. Não bloqueia busca nem afirma que a
segmentação original está correta.

Marcadores explícitos `Cedreno`, `Ced.` e `Cedr.` imediatamente antes de um
localizador passam a escolher a série externa `cedrenus`. Exemplo no OCR
PG110/665: `in Cedreno 11, 480`. O papel dos números fica marcado como
`external_locator_units_uninterpreted`; não se resolve essa referência com o
mapa Petropolitana nem se converte automaticamente `11` em um tomo romano.
O span literal do marcador externo acompanha a referência. Essa leitura foi
conferida no OCR, sem nova certificação visual de PG110/665.
