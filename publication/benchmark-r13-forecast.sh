#!/usr/bin/env bash
# Compare checked R12 transfer histories and R13 full-price joint panels.
# Paths may be "-" to run just one cohort. All three native datasets are
# required for a final panel, including empty or single-class outcomes.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-forecast: $*" >&2; exit 1; }
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r13-forecast.sh LEGACY|- PANEL|- NEW_DIR [--ab-only]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
legacy=$1
panel=$2
[[ $legacy != - || $panel != - ]] || die 'no data'
arms=(a b c ab ac)
if (( $# == 4 )); then
    [[ $4 == --ab-only && $panel != - ]] || die 'invalid fourth argument'
    arms=(a b ab)
fi
mkdir -- "$3"
out=$(realpath -e -- "$3")
sources=("$here"/benchmark-r13-forecast{.cpp,-features.hpp,-data.hpp,.sh} "$here"/bench-json.awk)
sha256sum -- "${sources[@]}" >"$out/inputs.sha256"
if [[ $legacy != - ]]; then
    legacy=$(realpath -e -- "$legacy")
    (cd "$legacy" && sha256sum --quiet -c verified.sha256)
    sha256sum -- "$legacy"/{verified.sha256,d*.tsv} >>"$out/inputs.sha256"
fi
keys='verified history history_frames history_sha256 work verify_work history_work elapsed_ns peak_bytes converged'
printf 'dataset\tbank\t%s\n' "${keys// /$'\t'}" >"$out/panel.tsv"
if [[ $panel != - ]]; then
    panel=$(realpath -e -- "$panel")
    for d in d1 d3 d4; do
        if (( $# == 3 )); then (cd "$panel/$d" && sha256sum --quiet -c SHA256SUMS); fi
        for arm in "${arms[@]}"; do
            p="$panel/$d/$arm"
            fields=$(awk -v keys="$keys" -f "$here/bench-json.awk" "$p/RESULT.json")
            read -r checked history n digest _ <<<"$fields"
            [[ $checked == true && $history == true && $n == 1 ]] || die "unexpected result: $d/$arm"
            [[ $(sha256sum <"$p/HISTORY.tsv" | cut -d' ' -f1) == "$digest" ]] || die "changed $d/$arm history"
            printf '%s\t%s\t%s\n' "$d" "$arm" "$fields" >>"$out/panel.tsv"
            sha256sum -- "$p"/{HISTORY.tsv,RESULT.json} >>"$out/inputs.sha256"
        done
    done
fi
cd "$out"
cxx=${CXX:-g++}
"$cxx" --version >compiler.txt
"$cxx" -std=c++20 -Wall -Wextra -Wpedantic -O3 "${sources[0]}" -o forecast
./forecast "$legacy" "$panel" "${@:4}"
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv forecast compiler.txt inputs.sha256 >SHA256SUMS
