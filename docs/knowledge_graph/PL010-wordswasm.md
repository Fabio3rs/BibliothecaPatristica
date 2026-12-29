# PL010 — morfologia latina com WordsWASM

O ambiente do piloto tem `wordswasm-cli@1.0.0` instalado globalmente via
npm. O comando `wordswasm` inclui o executável nativo de Linux x64 e a
base completa. A biblioteca JavaScript `wordswasm` não foi localizada
pelo Node na raiz do pdfocr ou em web. Não é preciso instalá-la para
o ensaio em lote.

## Reproduzir sem rede

Na raiz do pdfocr, com o registro do índice v2 gerado pelo GPT-5.4, execute
em Bash. A seleção preserva maiúsculas, ligaduras e diacríticos. Inclui
as palavras dos termos e das citações de entidades e questões. Exclui
as pontas de vínculos. Letras de notas editoriais também entram na amostra.

```bash
dir=$(mktemp -d)
echo "$dir"
wordswasm --version
jq -r '[.result.index | (.entities[].forms[], .issues[].source_terms[])
        | (.term, .text) | scan("\\p{L}[\\p{L}\\p{M}]*")] | unique[]' \
    arquivo-index-v2.json > "$dir/tokens"
wordswasm --format analysis-v4 --input "$dir/tokens" > "$dir/analysis.jsonl"
jq -s 'group_by(.status) | map([.[0].status,length])' "$dir/analysis.jsonl"
jq -c 'select(.query.text=="regis") | .analyses[]
       | [.lexeme.dictionary,.lexeme.entryId,.lexeme.dictionaryForm,.morphology]' \
    "$dir/analysis.jsonl"
```

Para comparar o build local do WordsWASM, gere uma WWDB temporária com
o empacotador do mesmo build. A base em dist/words-web foi recusada
por essa compilação por incompatibilidade de versão.

```bash
w=/mnt/projects/Projects/WordsWASM
"$w/build/wwdb_poc_pack" "$w/whitakers-words" "$dir/full.wwdb" dense
"$w/build/words_cli" --database "$dir/full.wwdb" --format analysis-v4 \
    --input "$dir/tokens" > "$dir/native.jsonl"
cmp "$dir/native.jsonl" "$dir/analysis.jsonl"
```

O SHA-256 da WWDB temporária e da distribuída pelo npm foi
`c33f62c19cf8f266986ba8c88e826c627509b2ad56649869111b3e3d799bcafd`.
O JSONL foi idêntico para as 388 grafias. O analisador retornou
`analyzed` para 375 e `unknown` para 13. A taxa mede cobertura lexical.
A amostra inclui grafias copiadas pelo modelo e não constitui um conjunto
de referência para a precisão das análises.

## Candidatos no índice

Em PL010:p311:b6@0, a forma pedida foi `rex`. O trecho literal foi
`callidissime fidem regis\n    eludit`. A interseção das entradas regulares
de `rex` com as das quatro palavras do trecho apontou apenas `regis`
e a entrada nominal `general/33682`, com forma de dicionário `rex, regis`.
O genitivo singular é uma análise disponível. Há também análises de plural
e uma leitura verbal de `rego` na entrada `general/33264`.

A [integração opcional no índice v2](kg_index_v2_cpp.md#revisão-morfológica-latina-opcional) valida primeiro a posição da citação.
Se o termo de uma palavra faltar, comparar as entradas regulares de cada
palavra desse intervalo. Guardar o termo solicitado, a grafia observada,
o intervalo UTF-8, as análises alternativas e a identidade da base.
Sinalizar para revisão. A correspondência lexical não identifica a pessoa
e não deve alterar o OCR. Fora desta versão da base, revalidar os IDs.

`Christum` e `Christus` compartilham a entrada 9569. Entre os desconhecidos
do lote estão `Auxentius`, `Auxentio`, `Auxentium` e `Gregorius`.
Preservar a busca literal independentemente da cobertura do dicionário.
