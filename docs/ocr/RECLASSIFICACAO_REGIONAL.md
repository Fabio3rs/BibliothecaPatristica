# Reclassificação experimental de recortes

A CLI C++23 compara alternativas locais com o OCR registrado por
`ocr-volume.cpp`. Execute na raiz do projeto. Se a página tiver várias
versões, selecione um único `page.json` pelo diretório de fingerprint.

```bash
dir=$(mktemp -d)
page=(.work/ocr-blocos/PO025/PO025-035/*/page.json)
./tools/ocr/cli/ocr-reclassify.cpp "${page[@]}" --threshold 50 > "$dir/grupos.jsonl"
./tools/ocr/cli/ocr-reclassify.cpp "${page[@]}" --osd-only > "$dir/osd.jsonl"
jq -c 'select(.decision=="suggest") | [.lines,.original.profile,.original.confidence,.candidate.profile,.candidate.confidence,.gain]' "$dir/grupos.jsonl"
```

O PNG precisa corresponder ao hash e às dimensões do JSON. A CLI agrupa as
linhas pelo bloco de origem, caixa OCR em pixels, perfil e PSM. Compara
a média das palavras com confiança disponível. Grupos vazios ficam fora.
A saída traz uma linha JSON por grupo abaixo do limiar e os diagnósticos
vão para stderr. O cache, os XMLs e os bancos permanecem intactos.

## Referência e escolha do modelo

- A opção `--versions` aponta por padrão para `data/ocr_versions.db`.
  A consulta em modo somente leitura exige volume, página e SHA-256 do PNG.
  São elegíveis XMLs OpenAI e Ollama. Para registros legados de origem
  desconhecida ou reconciliados do disco, o hash do texto precisa coincidir
  com a referência do cache. A ordem prioriza essa coincidência, depois a
  versão vigente e a mais recente. Versões Tesseract ficam excluídas.
- O ICU analisa as letras reais de cada bloco. Exige pelo menos 20 letras
  da escrita dominante e 80% de predominância. O pareamento combina a
  cobertura aproximada da caixa do recorte (margem de 20 em 1000) com a
  fração de trigramas do OCR encontrados no bloco, contando repetições.
  Uma região com texto ilegível pode gerar um teste pela geometria.
  Vários recortes podem corresponder ao mesmo bloco editorial.
- Sem banco, XML elegível ou correspondência clara, a CLI tenta OSD no
  recorte. A opção `--osd-only` força esse caminho. Aplicam-se os limiares
  de OSD do gerador de volume. Um modelo já presente no perfil é dispensado.
  O ICU identifica escritas, sem distinguir, por exemplo, francês de latim.
- A sugestão experimental exige confiança final de pelo menos 50, ganho
  de pelo menos 10 pontos, predominância da escrita esperada e ao menos
  metade das letras da leitura original. Com referência, exige também
  apoio positivo de trigramas sem redução. `--threshold` altera somente a
  triagem inicial. Os escores de modelos diferentes precisam de calibração.
  A decisão `suggest` é para revisão. O fluxo de produção permanece inalterado.

## Piloto PO025

Nas páginas 31, 33, 34, 35, 37, 39 e 40, selecionadas por suspeita de erro,
59 grupos ficaram abaixo de 50. Houve 29 testes e 20 sugestões de perfil
siríaco. Na página 35, o registro 328787 é XML legado de origem desconhecida.
As linhas 3–7 passaram de 30,49 para 55,97 e as linhas 9–16 de 23,32 para
51,67. O apoio de trigramas foi de apenas 16,2% e 15,2%. O OSD isolado
sugeriu árabe no primeiro caso e foi inconclusivo no segundo. Os resultados
medem mudança de perfil e confiança. A fidelidade exige revisão da imagem.

## Experimento integral PO025

O ensaio usou a mesma seleção de cache do manifesto de recuperação do volume,
com um único `page.json` por página, inclusive nas páginas 21, 110 e 111 com
dois resultados em disco. O controle usou `--osd-only`. Mantivemos o limiar
de 50 nas duas execuções. Não houve gravação nos bancos nem troca de XML.

Das 836 imagens, 832 tinham layout. Faltava layout nas páginas 3, 831, 833
e 834. Dez ficaram sem texto reconhecido (1, 2, 4, 10, 496, 632, 828, 830,
832 e 836). Foram contabilizados 19.341 grupos, dos quais 18.271 tinham
confiança mensurável. As duas execuções avaliaram exatamente os mesmos
7.706 grupos de baixa confiança em 771 páginas, sem erros de execução.

| Estratégia | Novos reconhecimentos | Aumento de confiança | Sugestões | Páginas com sugestão |
|---|---:|---:|---:|---:|
| Histórico + ICU com OSD de reserva | 2.079 | 1.264 | 493 | 205 |
| OSD isolado | 837 | 181 | 24 | 21 |

A consulta ao histórico encontrou registros OpenAI em 671 páginas da triagem,
XML legado de origem desconhecida em 96 e nenhuma referência elegível em
quatro. O pareamento com bloco editorial orientou 487 sugestões. Outras seis
vieram do OSD de reserva. Dos 7.706 grupos, 2.324 eram recortes curtos, 1.953
já incluíam o perfil indicado e 1.350 ficaram sem indício suficiente de escrita.
Em 1.586 testes a alternativa não passou pelos critérios de sugestão.

| Perfil sugerido | Grupos | Linhas | Páginas distintas | Confiança anterior | Nova |
|---|---:|---:|---:|---:|---:|
| migne | 302 | 433 | 122 | 25,57 | 74,73 |
| syr | 185 | 976 | 82 | 29,72 | 62,19 |
| cop | 4 | 27 | 3 | 23,34 | 53,99 |
| Cyrillic | 2 | 2 | 2 | 35,99 | 51,87 |

As médias são por grupo sugerido. Uma página pode aparecer em vários perfis.
A média das 493 sugestões subiu de 27,15 para 69,77. Há viés de seleção
porque a própria regra exige ganho. A fidelidade ao impresso segue em aberto.

O controle sugeriu 18 trocas para migne, seis para Cyrillic e nenhuma para
syr. Os métodos concordaram em 17 trocas, divergiram em quatro, e só um
deles propôs mudança em 475 grupos (472 no fluxo com histórico e três no
controle). Nas divergências das páginas 195, 288, 293 e 336, o fluxo com
histórico recuperou francês com migne e o controle produziu caracteres
cirílicos. As duas sugestões de Cyrillic por OSD de reserva (309 e 534)
também merecem revisão visual.

Há 105 sugestões com apoio positivo de trigramas inferior a 20%, incluindo
56 para syr. O apoio mediano para syr foi 25,9%. Como próxima validação,
revisar amostras por perfil e grau de concordância diretamente na imagem,
incluindo grupos mantidos. Uma régua única de semelhança pode desfavorecer
escritas em que a própria referência tem baixa qualidade.

## Revisão incremental com OSD local

`--rescan-osd DIR` carrega `DIR/osd.traineddata` com mínimo de 10 caracteres,
após a reclassificação e antes da divisão editorial opcional. O argumento
implica `--reclassify`. Mantenha a pasta de saída e o fallback anteriores para
reutilizar os rascunhos. Se faltarem, a CLI executará as etapas anteriores.

```bash
dir=$(mktemp -d .work/osd-XXXXXX)
./tools/ocr/cli/ocr-volume.cpp teste/PO025 --first 35 --last 54 \
    --fallback osd-migne --rescan-osd .work/benchmark-osd/models/real \
    --editorial-split --execute > "$dir/pages.jsonl"
jq -c '[.page,.osd_rescan.before.mean,.osd_rescan.after.mean,
        .osd_rescan.final.mean,.osd_rescan.confidence_drops]' "$dir/pages.jsonl"
```

A revisão usa os grupos físicos com caixa válida, PSM 6 ou 7 e palavras
com confiança mensurável. O OSD identifica escritas. Um perfil que já cobre a
escrita detectada é mantido, inclusive fra para Latin e migne para Greek.
Apenas uma sugestão de perfil diferente que passe o limiar de `osd_profile`
gera uma tentativa de OCR. O diretório `osd-rescan` usa o hash do modelo e
do rascunho precedente. Os resultados continuam experimentais.

A média considera cada palavra com confiança não negativa uma vez. O JSON
em `.json` contém `.osd_rescan.groups` com as decisões e os valores por grupo.
Uma queda recebe `confidence_drop`. A aceitação exige confiança mínima de
70, ganho de 10 pontos, escrita dominante confirmada por ICU, pelo menos
metade das letras e atribuição íntegra às linhas. Se a média da página cair,
todas as trocas dessa etapa são desfeitas. Compare `before`, `proposed` e
`after` para auditar a decisão. `final` mede a saída depois da etapa editorial
independente, que pode alterar a média. Compare também `words`, pois a
segmentação muda entre modelos. Confiança alta não comprova fidelidade.
