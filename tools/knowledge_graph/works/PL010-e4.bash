# Execute da raiz com bash. Só --execute envia pedidos.
set -euo pipefail
mode=${1:---dry-run}
if [[ $# -gt 2 || ( "$mode" != --dry-run && "$mode" != --execute ) ]]; then
    echo 'Uso: bash tools/knowledge_graph/works/PL010-e4.bash [--dry-run|--execute] [diretório]' >&2
    exit 2
fi
base=.work/kg_benchmark_v1
out=${2:-"$base/PL010-consolidation/E4-pilot"}
kg=(./tools/ocr/cli/kg-integrated.cpp "$base/PL010-scope/bounds.json"
    --work PL010_fragmenta_historica --start-span 0 --spans 113 --run 22
    --model gpt-6.3-astra --reasoning medium --max-tokens 128000 --timeout 1800)
mkdir -p "$out"
run=$(mktemp -d "$out/${mode#--}-XXXXXX")
echo "E4 · $run" >&2
rc=0
for v in e4-c e4-a e4-b; do
    echo "PL010 · $v · $mode" >&2
    options=("$mode")
    if [[ $mode == --execute ]]; then
        options+=(--db "$out/runs.db" --stream --stream-log "$run/$v.jsonl")
    fi
    status=0
    "${kg[@]}" --variant "$v" "${options[@]}" > "$run/$v.json" || status=$?
    if (( status > 1 )); then
        exit "$status"
    fi
    jq '{variant:.prompt.variant, mode, counts, tokens, cached, run_id,
         status:.result.status, usage:.result.usage, elapsed_ms:.result.elapsed_ms,
         validation:(.result.validation | del(.resolved,.cross_issue_candidates))}' "$run/$v.json"
    if (( status == 1 )); then
        # Preserve revisões locais, mas interrompa em falhas do provedor.
        jq -e '.result.status == "review" or .result.status == "truncated"' "$run/$v.json" >/dev/null || exit 1
        rc=1
    fi
done
jq -s 'map({variant:.prompt.variant, input:.tokens.input,
            status:(.result.status // .mode), cached, usage:.result.usage,
            counts:.result.validation.counts, errors:.result.validation.errors})' \
    "$run"/e4-{a,b,c}.json > "$run/summary.json"
echo "E4 · $run/summary.json" >&2
exit "$rc"
