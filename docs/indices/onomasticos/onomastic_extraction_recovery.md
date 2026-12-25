# Recuperação de uma seção onomástica omitida de PL074

Execução de 2026-11-07: `data/index_catalog/onomastic_pl074_20261107_004/`.
Código: `tools/indexing/onomastic_extraction_recovery.py`; CLI
`scripts/recover_onomastic_extraction.py`; seleção preservada em
`docs/fixtures/index_rebuild/onomastic_pl074_section.json`.

## Evidência de escopo

A seção começa na metade inferior de **PL074 físico 684**, com o título literal
`INDEX NOMINUM PROPRIORUM / VIRORUM AC MULIERUM.`. A parte superior ainda pertence
ao índice temático. O cabeçalho corrente já anuncia o índice de nomes: não pode
ser usado como limite de abertura. O parser exige o bloco com o título completo,
sem a paginação do cabeçalho, e guarda seu span. A classificação XML desse título
é `cabecalho`, por isso exigir apenas `texto_principal` perderia a abertura.
A seção termina em 688; 689 abre `INDEX CHOROGRAPHICUS IN VITAS PATRUM.`.

O catálogo atual tem registros de PL074 apenas de 694–713: **zero registros das
cinco páginas selecionadas**. É uma lacuna de seleção/execução e de gramática
especializada, não um conjunto já extraído cujo localizador falhou.

Foram vistos os fac-símiles completos `teste/PL074/images/PL074-684.png`,
`PL074-686.png` e `PL074-687.png`. Confirmam nomes e listas, homônimos separados
por travessão e anotações manuscritas. Em 686, a imagem traz LXXXIX/XC, mas o OCR
atual traz LXXIX/XC. Não usar o aparente salto OCR como prova de páginas ausentes.
Não se realizou transcrição humana independente integral.

## Gramática mecânica

- Delimitação por título literal atual e testemunho da abertura seguinte;
  sem bbox, lista de nomes manual ou hash bloqueante.
- Proprietário com inicial maiúscula, seguido de uma lista numérica;
  vírgulas/ponto-e-vírgula e quebras de linha após esses separadores preservadas.
- Travessões separam homônimos mesmo dentro da mesma linha. Hifenização de nome
  permanece literal no proprietário.
- Espaços entre números na mesma linha são preservados como separação OCR sem
  inventar a vírgula. Números em linhas independentes, sem separador, não são
  atribuídos automaticamente ao nome anterior.
- Letras alfabéticas isoladas não viram parte do nome.
- Uma ocorrência `Presbyter` sem nome principal recebe sinalização de contexto
  possivelmente herdado. `Vide` conserva sinalização de remissão textual.
- Números impressos são `printed_number`; não supomos que a paginação corresponda
  ao volume hospedeiro PL074. A obra Vitae Patrum e a edição devem orientar a
  localização posterior, incluindo eventual PL073.
- Cada nome, lista e número têm spans literais. Resíduos e tipos não corporais
  são preservados separadamente. Manuscritos e notas não são convertidos em
  nomes impressos automaticamente.

## Resultado medido

| Medida | Quantidade |
| --- | ---: |
| Páginas de extração | 5 |
| Ocorrências candidatas | 872 |
| Ocorrências numéricas nas listas | 1.943 |
| Registros anteriores nessas páginas | 0 |
| Caracteres dos blocos selecionados | 34.139 |
| Dentro de spans de entradas | 29.154 |
| Residuais, incluindo espaços/pontuação/cabeçalhos | 4.985 |
| Caracteres residuais não brancos | 1.742 |
| Números residuais no corpo | 10 |

As 872 linhas são ocorrências, não pessoas distintas nem comprovação de completude
impressa. Repetições históricas, variantes gráficas e homônimos são preservados.
A conservação contabiliza blocos OCR conhecidos; não mede texto ausente do OCR
nem comentários de geração dentro de `<notas>`.

Os dez números residuais do corpo estão em seis casos delimitados:

| Arquivo físico | Caso |
| --- | --- |
| 684 | `præfectus, 977`, contexto de Ablavius herdado sem repetição do nome |
| 684 | `509`, `600`, `623`, anotações manuscritas sem proprietário OCR |
| 685 | `875, 876`, continuação de Anastasius iniciada no arquivo anterior |
| 686 | `43`, assinatura de impressão, não referência de verbete |
| 687 | `866, 870`, continuação numérica sem separador após Polychronius |
| 688 | `846`, número isolado após Theodosius, atribuição não automática |

Um bloco `nota` de 688 contém Sisinius/Sisinnius e números. Foi conservado como
não corporal, e precisa distinguir manuscrito de impresso antes de ampliar essa
família. Esse caso é diferente de uma falha de localização.

O replay com um worker e a execução com 20 workers produziram exatamente o mesmo
conteúdo lógico:
`81c42dcabf28a5d3582db4b7d2e8c0c81464facd5e59db71ae33bed23f87727c`.
Oito testes novos e 17 regressões existentes passaram (25 no total). A auditoria
conferiu 3.687 spans literais, sem erro; não encontrou grupos repetidos com o mesmo
nome e lista de referências, inclusive entre páginas. Todos os spans retornam os literais correspondentes,
e não há sobreposição de consumo. Bancos canônicos, catálogo global e OCRs não
foram modificados.

## Reprodução e incorporação separada

```bash
python scripts/recover_onomastic_extraction.py \
  --plan docs/fixtures/index_rebuild/onomastic_pl074_section.json \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --workers 20 \
  --out data/index_catalog/onomastic_pl074_rebuild
```

`--catalog` é opcional e somente leitura, usado para comparação de cobertura e
identificação da integração posterior. SQLite de saída usa WAL e mantém esquema
compatível com os suplementos (`items`, `candidates`, `metadata`, `items_fts`).
Saem também `entries.jsonl`, `residuals.jsonl`, `pages.jsonl` e `summary.json`.
O diretório de saída deve ser novo. Não há inferência ou atualização automática.

Incorporação possível posteriormente, separada da reconstrução:

```bash
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/onomastic_pl074_rebuild/search.sqlite
```

Esse comando **não foi executado nesta entrega**. Mudança de OCR exige reconciliar
ocorrências antigas/novas, não acumular suplementos concorrentes da mesma fonte.
A próxima extensão de extração de alto retorno é o índice chorográfico 689–693,
com sua própria abertura e limite antes do material já cadastrado a partir de 694.
