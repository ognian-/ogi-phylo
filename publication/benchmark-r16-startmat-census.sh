#!/usr/bin/env bash
# Post-run assay only. Identity checks are independent of these rule counts.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo 'usage: benchmark-r16-startmat-census.sh ARCHIVE_ROOT OUT_ROOT CPU' >&2; exit 1; }
taskset -pc "$3" "$BASHPID" >/dev/null
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
A=$(realpath -e -- "$1")
H=$(realpath -e -- "$2")
bin=$H/census/private
out=$H/partitions
mkdir -- "$out"
sha256sum -- "$bin" "$here/benchmark-r16-startmat-inputs.tsv" > "$out/inputs.sha256"
for g in late portfolio donors frontier; do
    labels=(1 2)
    if [[ $g == late ]]; then labels=(ascending wide); fi
    files=()
    for i in "${labels[@]}"; do files+=("$H/$g-$i-literal/run/source.pb"); done
    for mode in literal normalized; do
        for i in "${labels[@]}"; do files+=("$H/$g-$i-$mode/run/witness.pb"); done
    done
    sha256sum -- "${files[@]}" >> "$out/inputs.sha256"
    PATH=/nonexistent "$bin" 2 "${files[@]}" > "$out/$g.tsv" 2> "$out/$g.score"
    # Check every reconstructed cost (including root differences) against
    # the independent R12 verifier, before drawing any retention conclusions.
    for i in "${labels[@]}"; do
        awk -F'\t' '$1=="event-0"{print $3 "\t" $4}' "$H/$g-$i-literal-replay/checked.tsv"
    done > "$out/$g.expected"
    for mode in literal normalized; do
        for i in "${labels[@]}"; do
            awk -F'\t' '$1=="winner"{print $3 "\t" $4}' "$H/$g-$i-$mode-replay/checked.tsv"
        done
    done >> "$out/$g.expected"
    diff -u "$out/$g.expected" <(head -6 "$out/$g.score" | cut -f2-3)
    if [[ -s $H/$g/counts ]]; then
        diff -u "$H/$g/counts" <(awk '$1=="raw"{print $2-1,$4,$5}' "$out/$g.tsv")
    fi
    cat "$out/$g.tsv"
done
# Native portfolio orders B,A,C. For this descriptive table keep A,B,C.
tree=$(awk -F'\t' '$1=="portfolio" && $2==3 {print $4}' "$here/benchmark-r16-startmat-inputs.tsv")
inputs=("$H/portfolio-1-literal/run/source.pb" "$H/portfolio-2-literal/run/source.pb" "$A/$tree")
sha256sum -- "${inputs[@]}" >> "$out/inputs.sha256"
PATH=/nonexistent "$bin" 3 "${inputs[@]}" > "$out/trio.tsv" 2> "$out/trio.score"
cat "$out/trio.tsv"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
