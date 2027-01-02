#!/usr/bin/env bash
# Desempenho por modelo e número de processos, com a máquina ociosa.
# benchmark-osd-perf.sh MANIFEST.jsonl SAIDA.tsv NOME=TESSDATA...
# Latência só da detecção. Vazão e memória incluem ler e conferir cada PNG.
set -euo pipefail
manifest=$1 out=$2; shift 2
work=$(mktemp -d); trap 'rm -rf -- "$work"' EXIT
lines=$(wc -l < "$manifest")
# Compila antes de medir.
head -1 "$manifest" > "$work/one.jsonl"
tools/ocr/cli/benchmark-osd.cpp run "$work/one.jsonl" "$work/one.tsv" 1 10 0 "$1"
printf 'model\tjobs\tregions\tp50_ms\tp90_ms\tp95_ms\tp99_ms\tregions_per_second\trss_mb\tmodel_bytes\n' > "$out"
for jobs in 1 4 12; do
    for model in "$@"; do
        /usr/bin/time -f '%e %M' -o "$work/time" \
            tools/ocr/cli/benchmark-osd.cpp run "$manifest" "$work/run.tsv" "$jobs" 10 0 "$model"
        read -r seconds rss < <(tail -1 "$work/time")
        tail -n +2 "$work/run.tsv" | cut -f10 | sort -n | awk -v name="${model%%=*}" -v jobs="$jobs" -v s="$seconds" \
            -v rss="$rss" -v bytes="$(stat -Lc %s "${model#*=}/osd.traineddata")" '
            { v[NR] = $1 }
            function q(p) { i = int(p * NR) + 1; return v[i > NR ? NR : i] }
            END { printf "%s\t%d\t%d\t%.1f\t%.1f\t%.1f\t%.1f\t%.2f\t%.0f\t%d\n", name, jobs, NR, q(.5), q(.9), q(.95),
                  q(.99), NR / s, rss / 1024, bytes }' >> "$out"
    done
done
[[ $(tail -n +2 "$out" | cut -f3 | sort -u) == "$lines" ]]
