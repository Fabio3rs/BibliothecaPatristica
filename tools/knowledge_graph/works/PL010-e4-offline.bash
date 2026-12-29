# Revalide os arquivos originais sem enviar nenhum pedido ao provedor.
set -euo pipefail
base=.work/kg_benchmark_v1
src=${1:?"Informe o diretório execute-* do piloto E4"}
out=$(mktemp -d "$base/PL010-consolidation/E4-offline-XXXXXX")
echo "E4 · $out" >&2
kg=(./tools/ocr/cli/kg-integrated.cpp "$base/PL010-scope/bounds.json")
for v in e4-a e4-b e4-c; do
    rc=0
    "${kg[@]}" --variant "$v" --replay "$src/$v.json" > "$out/$v.json" || rc=$?
    if (( rc > 1 )); then exit "$rc"; fi
    jq -e '.result.request_verified and (.result.validation.counts.pages_referenced > 0)
        and (.result.status == "valid" or .result.status == "review")
        and (.prompt.variant == "e4-c" or (.result.validation.cross_issue_candidates | type == "array"))' "$out/$v.json" >/dev/null
    jq '{variant:.prompt.variant,status:.result.status,counts:.result.validation.counts,errors:.result.validation.errors}' "$out/$v.json"
done
for model in gpt-6.2-sol gpt-6.1-terra; do
    "${kg[@]}" --variant e4-c --model "$model" --reasoning medium --dry-run > "$out/$model-plan.json"
done
for v in e4-a e4-b; do
    "${kg[@]}" --variant "$v" --cross-issue --dry-run > "$out/$v-cross-plan.json"
done
jq -s 'map({variant:.prompt.variant,model:.request.body.model,input:.tokens.input})' "$out"/*-plan.json
mkdir "$out/preview"
template=templates/kg-e4.html
{
    sed '/^<script id="data"/,$d' "$template"
    echo '<script id="data" type="application/json">'
    jq -cs 'map({key:(.prompt.variant|split("-")|last),
        value:{graph:.result.graph,validation:.result.validation,
        segments:(.request.body.messages[1].content | fromjson | .segments)}}) | from_entries' \
        "$out"/e4-{a,b,c}.json | sed 's/</\\u003c/g'
    echo '</script>'
    sed -n '/^<script>$/,$p' "$template"
} > "$out/preview/atlas.html"
echo "$out/preview/atlas.html" >&2
