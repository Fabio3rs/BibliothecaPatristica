# Ferramentas C++23 de OCR

Execute os comandos a partir da raiz do repositório. O `.cxx.conf` da raiz
configura os quatro executáveis principais. O `cxx_execute` lê somente a
configuração local ao lado do script e a configuração global. Os diretórios
`cli/` e `tests/` apontam para o mesmo workspace e para `modules/`.

| Comando | Função |
| --- | --- |
| `./tsv.cpp` | Extrair TSV e hOCR |
| `./dewarp.cpp` | Corrigir e comparar a geometria da página |
| `./detect-languages.cpp` | Classificar intervalos de linhas |
| `./ocr-regions.cpp` | Reconhecer regiões por perfil de idioma |
| `./tools/ocr/cli/ocr-page.cpp` | Reconstruir uma página multilíngue em XML, texto ou JSON |
| `./tools/ocr/cli/ocr-volume.cpp` | Validar um volume e gerar rascunhos XML com o cache regional |
| `./tools/ocr/cli/xml-from-tsv.cpp` | Inspecionar colunas e gerar XML |
| `./tools/ocr/cli/jev.cpp` | Avaliar a qualidade de recortes |
| `./tools/ocr/cli/jev-judge.cpp` | Comparar transcrições com a imagem |

Os módulos `png` e `language_cache` compartilham a leitura do PNG e do TSV
entre a detecção e o OCR regional. O módulo `language_detector` trata da
comunicação com o modelo e do reaproveitamento das classificações.
As regras de agrupamento e de escolha dos perfis ficam em `regions`.
Veja também a [documentação do JEV](../../docs/ocr/JEV_OCR.md).

## Lote local da Patrística Oriental

O [script de lote](../../patristicaoriental-blocos.sh) usa GNU Parallel
com um processo por volume em `teste/PO[0-9][0-9][0-9]/images`. A entrada
são os PNGs existentes. Execute a partir da raiz. O script usa quatro
processos e uma thread OpenMP por processo por padrão. Ajuste `JOBS` e
`OMP_THREADS` conforme a memória disponível. `DB` seleciona o banco de
idiomas e `OUT` seleciona a raiz de saída.

```bash
export OUT=.work/ocr-blocos JOBS=4 OMP_THREADS=1
mkdir -p "$OUT"

# Pré-verificação sem OCR regional nem chamadas externas
./patristicaoriental-blocos.sh > "$OUT/preflight.jsonl"
jq -r '.status' "$OUT/preflight.jsonl" | sort | uniq -c

# Piloto em três páginas
VOLUME=PO023 ./patristicaoriental-blocos.sh --first 770 --last 772 --execute > "$OUT/piloto.jsonl"

# Coleção PO inteira. Repetir com o mesmo OUT retoma o lote
./patristicaoriental-blocos.sh --execute > "$OUT/pages.jsonl"
jq -r '.status' "$OUT/pages.jsonl" | sort | uniq -c
jq -c 'select(.xml == null or .status != "ok")' "$OUT/pages.jsonl" > "$OUT/revisao.jsonl"
```

Para um volume sem GNU Parallel, use
`./tools/ocr/cli/ocr-volume.cpp teste/PO023 --execute --out .work/ocr-blocos`.
Os limites de página são inclusivos. O stdout contém um objeto JSON por
página e o stderr recebe os diagnósticos. A ordem entre volumes varia.

O processo lê `pdfocr-idiomas.sqlite3` em modo somente leitura. Verifica o
hash do PNG, a versão do Tesseract e o prompt da geometria do TSV. Reutiliza
os intervalos de linhas do classificador visual, disponíveis antes do lote.
O modelo grecolatino `migne` cobre `lat` e `grc` uma única vez no perfil,
inclusive dentro de combinações como `cop+migne`. O fluxo usa `Ethiopic`
para `gez` e `hye-calfa-n` para `hye`. Por padrão, linhas `und` ficam sem reconhecimento.
Um perfil com modelo ausente gera uma lacuna local e preserva as outras
regiões. A pré-verificação inspeciona os arquivos treinados. O carregamento
efetivo de cada perfil ocorre apenas em `--execute`.

| Estado | Significado |
|---|---|
| `ready` | Pré-verificação concluída, ainda pode haver linhas `und` |
| `missing_model` | Pré-verificação com arquivos treinados ausentes |
| `missing_layout` ou `missing_classification` | Sem material compatível no cache, página não processada |
| `ok` ou `review` | Rascunho gerado, com revisão estrutural pendente em `review` |
| `no_text` | Somente diagnóstico, nenhum texto reconhecido |
| `error` | Falha de execução, o volume termina com código 1 |

O lote não chama o detector nem o provedor LLM. Pendências de dados não
acionam o limite de falhas do GNU Parallel. O código 0 do lote exige
conferir o manifesto para determinar a cobertura efetiva.

### Conferência do manifesto

Uma interrupção do processo pode deixar um volume incompleto, mesmo
quando todos os registros emitidos são válidos. Para verificar a presença
de cada página e a ausência de duplicatas, use os mesmos volumes e limites
nos dois comandos de pré-verificação e execução.

```bash
jq -en --slurpfile pre "$OUT/preflight.jsonl" --slurpfile run "$OUT/pages.jsonl" '
  def ids: map([.volume,.page]) | sort;
  ($pre|ids) as $expected | ($run|ids) as $actual |
  ($expected|length)>0 and $expected==$actual and $actual==($actual|unique)'
```

O valor `review` pode ocorrer mesmo com todas as linhas reconhecidas.
Confira `line_status` para a cobertura do OCR, `typed` e `blocks` para a
classificação editorial e `fallback` para os perfis alternativos. O estado
`too_small` preserva no JSON a caixa de um recorte com menos de três pixels
de largura ou altura. Esses recortes podem derrubar o processo nativo
durante o reconhecimento multilíngue, como ocorreu no traço de 34 × 2 px
da PO010-104 com Tesseract 5.3.4. O estado `ok` não garante exatidão textual.

Cada resultado fica em `OUT/volume/imagem/chave/`. A chave incorpora PNG,
layout, classificação, intervalos, referência editorial, versão do mecanismo
e hashes dos perfis treinados. Os arquivos são gravados em diretório
temporário e publicados juntos por renomeação. Um resultado completo é
reutilizado após conferir os insumos e o hash do XML. Se houver corrupção,
o lote registra erro. Use outro `OUT` para uma execução independente.

- `draft.xml` é o rascunho usado por `main2.py`. Contém o
  texto do Tesseract em blocos com `tipo`, `script` e `bbox`. O XML de
  `text/` orienta os tipos por alinhamento sequencial com normalização
  grega. O nome canônico tem prioridade sobre o UUID. Referências ausentes,
  ambíguas, inválidas ou sem blocos deixam os tipos como `outro`.
- `page.json` guarda texto, palavras, vínculos, geometria, perfis, falhas e
  proveniência. O TSV é interno. Nenhum desses dados é enviado pela rede.

### Segunda passagem opcional por grupo

```bash
dir=$(mktemp -d)
./tools/ocr/cli/ocr-volume.cpp teste/PO025 --first 35 --last 40 \
    --fallback osd-migne --reclassify --execute > "$dir/pages.jsonl"
jq -c '{page,status,base_json,json,xml,reclassification}' "$dir/pages.jsonl"
```

Sem `--execute`, o comando faz somente a pré-verificação. Com `--reclassify`,
o gerador obtém o resultado regional original e usa o histórico de
`--versions data/ocr_versions.db` em modo somente leitura. Se o banco ou
uma referência útil estiver ausente, tenta OSD. O parâmetro `--fallback`
continua controlando a primeira passagem. Sem `--reclassify`, o fluxo usual
permanece inalterado. O adaptador regional do `main2.py` ativa essa opção para PO.

A segunda passagem usa os critérios do [experimento regional](../../docs/ocr/RECLASSIFICACAO_REGIONAL.md).
A decisão `accept` exige confiança final de pelo menos 70 e apoio de trigramas
de pelo menos 50% no bloco editorial. Essa decisão tem prioridade.

Para `syr`, a decisão auxiliar `accept_script` aplica a política B quando a
referência ICU indica siríaco e a escrita predominante original diverge.
Exige confiança de pelo menos 50, ganho de 15 pontos, pelo menos 90% das
letras em siríaco, aumento estrito do apoio textual, cobertura geométrica
de pelo menos 80% e preservação de ao menos 75% do número de letras.
A página continua em `review` mesmo que nenhum outro grupo esteja pendente.

Ambas as decisões exigem redistribuição completa das palavras nas linhas
originais. Sugestões baseadas somente no OSD, evidência insuficiente ou
distribuição ambígua conservam a leitura original. A versão 3 da segunda
passagem cria outra variante do cache e reaproveita a base compatível.

O campo `base_json` identifica o resultado inicial. Os campos `json` e
`xml` apontam para a variante em `reclassified/<hash>/`. O hash considera
a página original, os modelos, os critérios e a referência do histórico.
O campo `profiles` indica os perfis planejados na primeira passagem e
`reclassification.line_profiles` conta as linhas por perfil final.
No JSON detalhado, `reclassification.groups` registra textos, confiança,
origem e decisões `accept`, `accept_script`, `review` ou `keep` dos grupos triados.
O resumo inclui `accepted`, `review`, `kept`, `tested` e `errors`. O total
`accepted` já inclui o subconjunto `accepted_script`.
A decisão `review` conserva o texto inicial. Os tipos editoriais e a escrita
são recalculados após as trocas. Os arquivos em `text/` permanecem intactos.

### Integração com main2.py

Nos volumes `PO` seguidos de dígitos, a verificação, o reprocessamento
comparativo e `--tesseract-cache-only` chamam `ocr-volume.cpp` com
`--first N --last N --fallback osd-migne --reclassify --rescan-osd DIR --editorial-split --execute`.
O adaptador identifica o rascunho como `regional-xml-v3`. Se a média de confiança
por palavra cair na divisão editorial, usa o XML da revisão OSD imediatamente
anterior. Em caso de empate mantém a divisão editorial. O log mostra ambas
as médias e a origem escolhida. O campo `tesseract_source` registra esse JSON.
O diretório padrão é `.work/benchmark-osd/models/real`. Sem o modelo local
padrão, o adaptador avisa e usa apenas a reclassificação (`regional-xml-v2`).
Defina `PDFOCR_REGIONAL_OSD` com o diretório contendo `osd.traineddata`
para exigir o modelo. Um caminho explícito inválido causa erro. A decisão e as
métricas ficam no JSON de auditoria, fora do XML enviado ao modelo.
O gerador confere os insumos antes de reutilizar o cache, inclusive a
transcrição anterior. Use `PDFOCR_REGIONAL_DB` e `PDFOCR_REGIONAL_OUT` para
mudar os padrões `pdfocr-idiomas.sqlite3` e `.work/ocr-blocos`. Caminhos
relativos partem da raiz do projeto. Com `--tesseract-cache-force`, cada
página é recalculada em uma pasta `recompute-*` separada para comparação.

A verificação lexical usa o texto corrido de `page.json`. No reprocessamento
comparativo, a LLM recebe a imagem, o conteúdo de `draft.xml` e a transcrição
anterior quando disponível. Os estados `ok` e `review` fornecem rascunhos.
Os tipos herdados da transcrição anterior exigem conferência na imagem.
Sem layout, classificação, modelo ou texto, o log indica a lacuna. A verificação
mantém os demais testes e pula a comparação lexical. Se houver reprocessamento,
o campo do Tesseract fica vazio. Falhas do comando ou de integridade interrompem
a comparação antes da chamada ao modelo. A primeira transcrição sem comparação
e `--do-not-reprocess-compare` preservam o fluxo por imagem.
As demais coleções continuam com `--lang` e `data/tesseract.db`.

### Perfis alternativos no lote

Use a mesma política na pré-verificação e na execução. O cache de idiomas
continua em modo somente leitura. A detecção OSD ocorre localmente também
na pré-verificação quando solicitada.

```bash
VOLUME=PO022 ./patristicaoriental-blocos.sh --first 734 --last 736 --fallback osd
VOLUME=PO022 ./patristicaoriental-blocos.sh --first 734 --last 736 --fallback osd --execute
```

| `--fallback` | Comportamento |
|---|---|
| `off` | Padrão. Mantém as lacunas originais. |
| `script` | Substitui `chu` ausente por `Cyrillic` se instalado, inclusive em perfis mistos. |
| `osd` | Inclui `script` e tenta identificar a escrita de regiões `und` pelo Tesseract OSD. |
| `osd-migne` | Inclui `osd` e tenta `migne` quando a escrita é inconclusiva. Pode gerar ruído. |

OSD estima escrita e orientação. Por exemplo, uma resposta `Latin` não
distingue francês de latim. O lote respeita perfis conhecidos, não gira
o PNG e mantém as caixas originais. Quando o bloco inteiro está sem
classificação, usa uma detecção por bloco. Dentro de um bloco parcialmente
classificado, consulta apenas o recorte desconhecido. O limiar experimental
de confiança da escrita é 2,0 ou 1,25 para `Greek` e `Latin` em blocos de
três ou mais linhas. Essa pontuação não é uma probabilidade. Uma escrita
confiante sem mapeamento ou sem modelo disponível continua em revisão.

Nos modos OSD, uma página sem classificação compatível mas com TSV
válido entra como `und` e recebe `classification_missing=true`. Sem TSV
compatível continua como `missing_layout`. O campo `profiles` conta regiões
por perfil efetivo. `fallback` resume as decisões, incluindo `unresolved`.
No `page.json`, `inputs.fallback` guarda a decisão por intervalo de alvos
(índices inclusivos a partir de 1, na ordem de leitura planejada), o perfil
pedido e o efetivo. As linhas conservam `languages` e `source_id` originais.
Resultados com perfil alternativo exigem revisão, mesmo quando todas as
linhas produziram texto. Para auditar, filtre o manifesto com
`jq -c 'select(.fallback_regions)' "$OUT/pages.jsonl"`.

## Reconstrução da página

```sh
img=teste/PO023/images/PO023-771.png
./tools/ocr/cli/ocr-page.cpp "$img"
./tools/ocr/cli/ocr-page.cpp "$img" --format text --columns off
./tools/ocr/cli/ocr-page.cpp "$img" --format json --verbose
```

O modo padrão equivale a `--dry-run`. Executa Tesseract localmente sobre o
PNG e abre `pdfocr-idiomas.sqlite3` somente para leitura. Aceita `--db` e
`--layout` com o TSV completo original, inclusive palavras. A classificação é
validada pelo PNG e pelo prompt da geometria original antes de planejar cortes.
O conteúdo novo vem do reconhecimento regional. Os textos do TSV inicial
auxiliam apenas na detecção de geometria e marcadores.

Com `--columns auto`, a divisão requer apoio de linhas vizinhas. Cada
fragmento separado recebe o conjunto de idiomas da linha original e passa
individualmente pelo PSM 7. Linhas compatíveis do mesmo bloco podem usar
PSM 6. Linhas sem palavras atribuídas ou com associação ambígua passam
novamente pelo PSM 7. Com três ou mais colunas, a ordem original é mantida
para revisão. Use `--columns off` para comparar com a sequência do detector.

Nesta CLI, lat/grc usam migne, gez usa Ethiopic e hye usa hye-calfa-n.
Os outros idiomas usam seus códigos. `und` gera uma lacuna explícita no JSON.
O XML padrão usa caixas normalizadas em 0–1000. O texto puro separa blocos
por linha vazia. Os diagnósticos saem em stderr. A saída 1 indica erro
impeditivo e 2 indica cobertura incompleta ou geometria para revisão.
Sem texto reconhecido, somente o JSON traz uma página para diagnóstico.

### Tipos editoriais do XML da LLM

Para experimentar a transferência de `tipo`, forneça o XML da mesma página.
Confira o volume e o número físico, pois o XML pode não identificar a imagem.

```sh
./tools/ocr/cli/ocr-page.cpp teste/PO023/images/PO023-771.png \
    --editorial teste/PO023/text/*-771.txt --format json
```

O modo é opcional e local. Usa apenas os filhos `bloco` de `pagina`.
Preserva o texto, a ordem, o script e as caixas do Tesseract. O XML de saída
recebe o tipo escolhido. No JSON, `editorial.source_block` identifica a
posição do bloco de origem entre os blocos da LLM, contando a partir de 1.
Uma referência pode atender vários blocos do Tesseract.

O algoritmo mede a fração de sequências distintas de quatro caracteres
alfanuméricos do Tesseract presentes na referência após case folding do ICU.
Exige ao menos seis sequências comuns. A pontuação experimental combina
80% dessa fração e 20% de proximidade. A distância do centro do recorte
até a caixa da LLM usa coordenadas de 0 a 1000. Dentro da caixa a proximidade
vale 1, fora dela decai como `exp(-distância/120)`. Uma caixa ausente ou
inválida recebe peso neutro de 0,5 nessa parcela e aparece como `null`.

Exige suporte textual de 0,35, pontuação de 0,55 e vantagem de 0,12 sobre
outros tipos. Também confere as linhas para detectar tipos conflitantes
(`mixed`) ou extremidades com pouco apoio. Em caso de conflito ou evidência
insuficiente (`unresolved`), mantém `outro` e sinaliza revisão com saída 2.
Os indicadores são heurísticos. Mesmo um resultado `matched` pode herdar
um erro editorial da LLM. XML inválido ou sem blocos gera saída 1.

### Alinhamento editorial por linha

Acrescente `--editorial-lines` a `--editorial` para testar a divisão de
blocos. O reconhecimento do Tesseract é o mesmo nos dois modos.

```sh
./tools/ocr/cli/ocr-page.cpp teste/PO023/images/PO023-771.png \
    --editorial teste/PO023/text/*-771.txt --editorial-lines --format json
```

O algoritmo compara cada linha inteira ao trecho mais próximo de cada
bloco da LLM por distância de Levenshtein semiglobal. Ignora prefixos e
sufixos da referência, pontuação, espaços e diferenças de caixa. Exige
dez caracteres alfanuméricos em cada entrada. A similaridade é 1 menos a
distância dividida pelo comprimento da linha. Os pesos de texto e posição
continuam em 80% e 20%. O limiar experimental é de 0,65 de similaridade,
0,63 de pontuação e 0,12 de vantagem sobre a segunda referência.

No JSON, cada linha informa `candidate_block`, `candidate_tipo`,
`candidate_proximity`, `alignment` (similaridade textual) e `aligned`.
Um candidato com `aligned=false` serve apenas para inspeção. O corte exige
que duas linhas vizinhas apontem para referências distintas, ambas com
vantagem mínima e similaridade de pelo menos 0,50. Pelo menos uma linha
precisa ter sido aceita. Uma parte recebe `tipo` somente se todas as suas
linhas forem aceitas para a mesma referência. Caso contrário fica como
`outro` para revisão. Neste modo `text_support` é a média de `alignment`.

As partes conservam o registro TSV de origem. O campo
`editorial_continuation` identifica a continuação de um bloco dividido.
As caixas são recalculadas pela união das caixas das linhas e o ICU
reavalia a escrita pelas palavras de cada parte. A saída em texto puro
preserva os separadores originais.

### Sequência e comparação do grego

```sh
./tools/ocr/cli/ocr-page.cpp teste/PO016/images/PO016-457.png \
    --editorial teste/PO016/text/*-457.txt --editorial-sequence \
    --editorial-greek-fold --format json
```

`--editorial-sequence` inclui o alinhamento por linha. Na segunda passagem,
procura lacunas de até três linhas entre duas associações independentes
no mesmo bloco físico e na mesma referência da LLM. As âncoras precisam
estar em ordem e sem sobreposição. O algoritmo de Levenshtein guarda o
início e o fim da melhor ocorrência e repete a busca apenas no intervalo
restante entre as âncoras. Uma linha recuperada consome seu trecho e
não se torna uma nova âncora.

A referência precisa já ter sido a melhor candidata com vantagem de 0,12.
A semelhança local deve atingir 0,55 e ficar no máximo 0,03 abaixo da
melhor semelhança original. O JSON sinaliza essas associações com
`contextual=true`. O par `reference_span_normalized` delimita a ocorrência
na referência candidata em pontos de código alfanuméricos normalizados,
com início inclusivo e fim exclusivo. Esses índices não servem como
offsets UTF-8 no XML. Para linhas rejeitadas o intervalo é apenas diagnóstico.

`--editorial-greek-fold` pode acompanhar qualquer um dos dois modos por
linha. Para comparar, reduz letras gregas decompostas pelo ICU à base
antes do case folding, incluindo a remoção do iota subscrito. A transcrição
e as palavras reconhecidas permanecem intactas. Essa opção pode aproximar
palavras distintas. Use-a para avaliar alinhamentos e confira o original
antes de citar ou interpretar uma leitura.

### Plano de revisão por região

Os formatos `plan` e `html` ativam a sequência e exigem `--editorial`.
Use o XML da mesma página e um diretório novo para a saída. O código 2
indica dados disponíveis com revisão pendente. O código 1 indica falha.

```sh
dir=$(mktemp -d)
img=teste/PO023/images/PO023-771.png
./tools/ocr/cli/ocr-page.cpp "$img" --editorial teste/PO023/text/*-771.txt \
    --editorial-greek-fold --format html > "$dir/PO023-771.html"
./tools/ocr/cli/ocr-page.cpp "$img" --editorial teste/PO023/text/*-771.txt \
    --editorial-greek-fold --format plan > "$dir/PO023-771.json"
```

O HTML contém o PNG e o plano JSON. Abra-o localmente, alterne as
camadas e selecione um bloco para conferir as linhas. **Salvar plano JSON**
exporta o plano da mesma execução. Ao gerar relatórios para terceiros,
lembre que eles incluem o fac-símile, a transcrição e o caminho da imagem.

No contrato `ocr-editorial-plan-v1`, todas as caixas usam os extremos
`[x1,y1,x2,y2]` em pixels do PNG identificado por `png_sha256`. O hash
`xml_sha256` identifica a referência fornecida. Blocos são numerados a
partir de 1. Linhas usam índices a partir de 0 em `lines`, com o registro
TSV original em `source_row`. O valor 0 em `source` indica linha sem vínculo.

- `llm_box` é a caixa aproximada convertida para pixels ou `null` quando
  ausente ou inválida. `outside_llm` lista âncoras cujo centro fica fora dela.
- Cada entrada de `regions` reúne os limites observados das âncoras de
  uma zona de coluna. As listas `unresolved` e `foreign` apontam linhas
  sem vínculo ou de outros blocos com centro dentro da região. As caixas
  podem se sobrepor e conter espaços vazios.
- `uncovered` lista intervalos sem apoio na referência normalizada.
  `partial_edges` alerta para início ou fim sem âncora. Uma diferença de
  leitura também pode gerar uma lacuna. Quando não há âncoras, o bloco
  permanece no relatório com `regions` vazio.
- `retry_candidates` propõe recortes por linha com o perfil anterior.
  `weak_ocr` indica falha de leitura ou confiança média abaixo de 60.
  `unaligned` indica ausência de associação. Antes de repetir o OCR,
  confira a geometria e o perfil. Nenhum recorte é reprocessado ou
  publicado automaticamente.

### Escrita dos blocos

O campo `script` em C++, XML e JSON segue o vocabulário dos prompts de
`main2.py`. A reconstrução conta letras por escrita Unicode (ICU) em palavras
com confiança de pelo menos 60. Exige pelo menos três letras confiáveis e
cobertura de um terço das letras do bloco. Cada escrita precisa de três
letras e 10% das letras confiáveis para participar da decisão. Duas ou mais
escritas relevantes produzem `misto`. Evidência insuficiente ou uma escrita
única fora do vocabulário produz `desconhecido`. Os limites são heurísticos.
A classificação não altera o texto, os idiomas detectados ou o tipo editorial.

### Revisão visual e integração

Para conferir fidelidade, forneça o PNG junto com `--format json`. Confira
o SHA-256 e compare o texto corrido com os blocos e respectivos recortes
na ordem de leitura. As caixas JSON são [x, y, largura, altura] em pixels
absolutos do PNG. Em cada linha, `bbox` delimita o alvo e `ocr_bbox` delimita
a região efetivamente reconhecida. `source_id` é a linha do detector,
`source_row` é o registro do TSV, `source_words` são os registros físicos e
`split` sinaliza idiomas herdados. As palavras reconhecidas têm caixas e
confianças próprias. `low_confidence` indica média de confiança das palavras
abaixo de 60, um critério heurístico para priorizar inspeção. A saída 0 e
`needs_review=false` indicam cobertura e geometria sem alertas estruturais.
Ainda podem existir erros de grafia, idioma, ordem ou sentido.

Uma etapa C++23 pode receber diretamente o resultado com dados próprios,
sem interpretar stdout ou manter Tesseract e SQLite abertos.

```cpp
import std;
import pdfocr.ocr.page;

void inspect(const pdfocr::ocr::ReconstructedPage &page) {
    for (const auto &reading : page.readings) {
        const auto &line = page.line(reading.target);
        std::println("L{} {} {}", reading.target.original_id, reading.profile, line.text);
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        return 1;
    }
    const auto page = pdfocr::ocr::recognize_page(argv[1]);
    inspect(page);
    return page.needs_review() ? 2 : 0;
}
```

Para trabalhar por bloco, percorra `page.geometry.blocks`. Para exportar,
use `page_text(page)`, `page_json(page)` ou `write_page_xml(page.geometry)`
com o módulo `pdfocr.ocr.xml`. O resultado fica em memória.

## OCR regional com idiomas já detectados

Na raiz, execute uma página com o PNG original e o cache do detector.

```sh
./ocr-regions.cpp teste/PO023/images/PO023-771.png @cache --store --ethiopic-for-gez
```

O argumento `@cache` seleciona a classificação mais recente em
`pdfocr-idiomas.sqlite3` compatível com o SHA-256 do PNG e o hash do prompt
que inclui a geometria ordenada. Não há consulta à rede. Use `--db caminho`
para trocar de banco. Se o detector recebeu geometria externa, forneça o mesmo
`--layout arquivo`. Um JSONL do detector também pode substituir `@cache`.
Nesse caso, o vínculo é pelo caminho da imagem e pela cobertura das linhas,
sem verificação do hash do prompt.

O perfil usa `migne` para latim e grego antigo. Os demais códigos identificam
os modelos Tesseract. A opção `--ethiopic-for-gez` troca o modelo `gez` pelo
modelo de escrita `Ethiopic` sem alterar os idiomas detectados. O PSM é 7
para uma linha e 6 para várias. A opção `--compare-lat-grc` acrescenta uma
variante `baseline` nas regiões que usam `migne`.

Sem `--store`, o banco é aberto somente para leitura. Com a opção, cada
execução cria um novo `run_id` em uma transação por página. O JSONL continua
em stdout. O ID e os diagnósticos saem em stderr. O banco guarda o TSV
com coordenadas no PNG original e palavras com confiança. Uma região pode
conter várias linhas e um bloco pode gerar várias regiões. Os números das
linhas de entrada delimitam a região. A segmentação interna do OCR pode mudar.

```sql
SELECT r.run_id, r.image_path, b.block, b.first_line, b.last_line,
       b.ranges, b.profile, b.status, b.text, b.error
FROM regional_runs_v1 r JOIN regional_blocks_v1 b USING (run_id)
WHERE r.run_id = 1 AND b.variant = 'ocr'
ORDER BY b.first_line;
```

Regiões com `und` ficam como `uncertain`. Falhas do Tesseract ficam como
`error` e causam saída 1 mesmo quando a transação foi gravada. Verifique
também `empty` antes de considerar o texto completo.

### Benchmark offline da reclassificação

Execute da raiz com o manifesto de uma execução de `ocr-volume.cpp --reclassify --execute`.
Preserve os caminhos dos JSON originais, das variantes e dos PNG. Escolha um destino novo.

```bash
./tools/ocr/cli/ocr-reclassify-benchmark.cpp "$OUT/pages.jsonl" \
    --versions data/ocr_versions.db --out .work/benchmark-reclassify-novo
```

O comando consulta o histórico somente para leitura, sem OCR ou inferência.
O resumo sai em stdout e em `summary.json` ao concluir. Uma execução interrompida pode deixar
arquivos parciais. O manifesto aceita uma linha por volume e página. Falta de layout entra na contagem,
e erros de página, hashes divergentes das referências necessárias e duplicatas interrompem a execução.

- `candidates.jsonl` registra os pares testados, a decisão original, as políticas elegíveis,
  a caixa em pixels do PNG original e os blocos históricos correspondentes.
  O identificador combina volume, página e ordem do teste dentro da página.
- `policies.tsv` agrega decisões e simulações por perfil. As políticas cumulativas consideram
  grupos em revisão ou aceitos por escrita com referência ICU e sem falha conhecida de atribuição de linhas.
  A exige escrita original divergente, pelo menos 90% das letras na escrita esperada,
  ganho de 15 pontos, confiança de 50 e aumento estrito do apoio textual.
  B exige também cobertura geométrica de 80% e preservação de 75% do número de letras.
  C acrescenta confiança de 60 e apoio de 20%. D eleva esses mínimos para 65 e 30%.
  Os grupos ainda precisam passar pela reconstrução antes de qualquer substituição.
- `similarity.tsv` compara original e candidato com o bloco de referência ICU inteiro.
  A primeira medida reproduz os trigramas do cache. As demais usam NFKD, case folding e
  letras em ordem lógica, com espaços apenas para palavras e trigramas espaçados.
  Sobreposições consideram multiplicidade e usam o recorte como denominador.
  Levenshtein global usa 1 − distância / comprimento máximo. Smith-Waterman local
  usa +2, −1 e −2 para acerto, troca e lacuna, dividido por duas vezes a extensão do recorte.
  LCS usa a extensão do recorte. Os três últimos campos recebem NA se uma sequência estiver
  vazia ou se o produto dos comprimentos superar oito milhões. Grupos OSD sem referência
  original ficam fora desta tabela.
- `confidence-by-model.tsv` e `confidence-by-volume.tsv` usam linhas originais alinhadas,
  com oito ou mais letras, confiança disponível, escrita predominante compatível e o mesmo
  hash da referência editorial. Essa seleção favorece boas leituras. PSM 0 e faixa −1
  indicam agregados. Faixas de confiança têm largura 10, com 100 incluído na última.
- `consensus.tsv` usa o mesmo volume, página e SHA-256 do PNG. Inclui a referência do cache
  e as versões OpenAI e Ollama disponíveis. Elimina XML repetido por hash e blocos repetidos
  pelo texto normalizado. Conta provedores identificados entre os representantes restantes.
  Versões diferentes podem derivar da mesma leitura. A concordância considera a escrita esperada.
- Abra `samples/index.html` mantendo os arquivos vizinhos. A seleção determinística usa os
  menores hashes dos IDs por estrato, até 100 siríacos flexíveis e 50 em cada uma das outras
  quatro categorias. Confiança alta tem prioridade sobre o estrato flexível.
  As escolhas ficam em memória. Exporte o JSON antes de recarregar ou fechar.
  O visualizador funciona offline. O diretório contém textos e imagens do corpus.

Testes locais com `./tools/ocr/tests/retry_benchmark.cpp`, `./tools/ocr/tests/reclassify.cpp`
e `./tools/ocr/tests/volume_retry.cpp`.

### Diagnóstico de leitura RTL

A [investigação de ordem, alinhamento e modelos](../../docs/ocr/RTL_REGIONAL.md)
usa `ocr-rtl-benchmark.cpp` e o arquivo `candidates.jsonl` do benchmark de reclassificação.
A execução padrão consulta o cache. Apenas `--rerun` faz reconhecimento local.

### Divisão editorial opcional no ocr-volume.cpp

A opção `--editorial-split` inclui `--reclassify` e testa a separação de um
cabeçalho latino sobre corpo siríaco. Use a mesma opção na pré-verificação
e na execução. Sem `--execute` não há OCR nem publicação de rascunhos.

```bash
dir=$(mktemp -d)
./tools/ocr/cli/ocr-volume.cpp teste/PO025 --first 35 --last 54 \
    --fallback osd-migne --editorial-split --execute > "$dir/pages.jsonl"
jq -r '.editorial_split.status // .status' "$dir/pages.jsonl" | sort | uniq -c
jq -c 'select(.editorial_split.status == "split") | {page,xml,editorial_split}' "$dir/pages.jsonl"
```

O lote `patristicaoriental-blocos.sh` repassa a opção. O adaptador de `main2.py`
continua usando somente a reclassificação. As variantes editoriais ficam
em `editorial-split/<hash>/`. A chave inclui a SHA-256 do JSON reclassificado,
a versão da etapa e os modelos fra, migne e syr. Os caminhos `json` e `xml`
sempre identificam a saída escolhida quando disponível. `base_json` identifica
a primeira passagem e `reclassified_json` identifica a entrada da variante.

- `split` publica XML e JSON correspondentes, com estado de página `review`.
  O resumo registra a linha, o perfil e a pontuação do cabeçalho e se houve
  troca de corpo. `unchanged` indica separação sem trocar a leitura do título.
- `insufficient_text` mantém o XML e registra na variante as tentativas sem
  apoio textual suficiente. O JSON detalhado contém `editorial_split.header.trials`.
- `no_match`, `missing_reference`, `missing_model` e `no_text` preservam a saída
  anterior sem duplicá-la. A ausência de layout permanece em `status`.
- `reclassification.groups` conserva as decisões da segunda passagem.
  `reclassification.line_profiles` reflete os perfis finais, inclusive após
  a divisão. Linhas reavaliadas preservam os IDs e as caixas físicas originais.
  A caixa efetiva do OCR, as palavras e as confianças acompanham a leitura escolhida.

### Piloto de divisão editorial na PO

```bash
dir=$(mktemp -d)
./tools/ocr/cli/ocr-volume.cpp teste/PO025 --first 35 --last 54 \
    --fallback osd-migne --reclassify --execute > "$dir/pages.jsonl"
./tools/ocr/cli/ocr-editorial-split.cpp "$dir/pages.jsonl" \
    --out "$dir/drafts" > "$dir/comparison.jsonl"
jq -c 'select(.status=="split") | [.page,.header.selected,.body.changed]' "$dir/comparison.jsonl"
./tools/ocr/tests/editorial_split.cpp
```

O piloto procura um cabeçalho latino sobre texto principal siríaco.
Usa o XML anterior em `row.reference` após conferir seu SHA-256 com o cache.
A origem do arquivo pode ser legada. A primeira linha física e ao menos uma
linha seguinte precisam pertencer ao mesmo bloco e recorte PSM 6.
O centro vertical tolera até 25 unidades além da caixa do cabeçalho
na escala de 0 a 1000. A cobertura horizontal mínima é de 60% da linha.
Fragmentos contíguos de cabeçalho na mesma faixa vertical podem formar
uma referência. A detecção de escrita ignora marcadores de ilegibilidade.

O Tesseract testa PSM 7 com fra, fra+migne e migne sobre a linha física
com margens de 0, 2, 4, 8, 12 e 16 pixels. A seleção usa similaridade
de edição alfanumérica, sem acentos, com confiança como desempate.
Exige pontuação mínima de 0,75 e ganho de 0,10. Se a leitura original
atingir 0,85, pode ser mantida ao separar a linha. Pontuação 1 não garante
igualdade de pontuação gráfica, espaços ou diacríticos.

O corpo é testado separadamente com syr. Exige reconstrução completa,
escrita dominante siríaca, confiança de pelo menos 50, apoio textual
por trigramas de 10% ou mais, ganho superior a dois pontos percentuais
e preservação de pelo menos 75% da extensão em letras.
O XML usa os textos reconhecidos e as caixas físicas. Só são emitidos XML
para páginas com divisão, no máximo uma por página. O JSONL registra
também páginas sem divisão. Os limiares são experimentais e as medidas
de concordância são usadas na própria seleção. Revisar os resultados
na imagem antes de adotar essa etapa no fluxo do main2.py.
