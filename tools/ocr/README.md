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
| `./tools/ocr/cli/xml-from-tsv.cpp` | Inspecionar colunas e gerar XML |
| `./tools/ocr/cli/jev.cpp` | Avaliar a qualidade de recortes |
| `./tools/ocr/cli/jev-judge.cpp` | Comparar transcrições com a imagem |

Os módulos `png` e `language_cache` compartilham a leitura do PNG e do TSV
entre a detecção e o OCR regional. O módulo `language_detector` trata da
comunicação com o modelo e do reaproveitamento das classificações.
As regras de agrupamento e de escolha dos perfis ficam em `regions`.
Veja também a [documentação do JEV](../../docs/ocr/JEV_OCR.md).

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
