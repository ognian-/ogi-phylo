#!/usr/bin/env bash
# Reprice a strict historical prefix plus any subset of its next batch.
# SELECT is a list of original primitive IDs, one per line. The basis
# option requires a native runtime with --append. No generation here.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-prices-fit: $*" >&2; exit 1; }
(( $# >= 7 && $# <= 8 )) || die 'usage: benchmark-r15-prices-fit.sh BINARY PARENT GROWTH_HISTORY FRAME SELECT NEW_DIR CPU [append|bank]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
parent=$(realpath -e -- "$2")
history=$(realpath -e -- "$3")
frame=$4
selected=$(realpath -e -- "$5")
mode=${8:-append}
[[ $frame =~ ^[1-9][0-9]*$ && $mode =~ ^(bank|append)$ ]] || die 'invalid frame or mode'
taskset -cp "$7" $$ >/dev/null
mkdir -- "$6"
cd -- "$6"
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum | cut -d' ' -f1; }
growth=$(dirname -- "$history")/RESULT.json
[[ $(fields "$growth" 'verified history_sha256') == "$(tab true "$(digest < "$history")")" ]] || die 'invalid growth history'
sha256sum "$bin" "$parent"/{proof.txt,source.pb,discovery.bin,RESULT.json} "$history" "$growth" "$selected" \
    "$here"/{benchmark-r15-prices-export.cpp,benchmark-r15-prices-fit.sh,benchmark-r13-forecast-data.hpp,bench-json.awk} > inputs.sha256
"${CXX:-g++}" -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r15-prices-export.cpp" -o export
./export "$history" "$frame" "$selected" expanded.bank map.tsv > extent.tsv
read -r np cuts extra candidates < extent.tsv
[[ $(fields "$parent/RESULT.json" 'verified final_rows') == "$(tab true "$((np+cuts))")" ]] || die 'incompatible parent extent'
cmd=(taskset -c "$7" env PATH=/nonexistent "$bin" refit --fast --history --resume "$parent"
     "--$mode" "$PWD/expanded.bank" --work 400000000000 --verify-work 100000000000 --seconds 3600
     --memory-mib 4096 --out "$PWD/run")
{ printf '%q ' "${cmd[@]}"; echo; } > command
"${cmd[@]}" > log.json 2> error || { cat error >&2; exit 1; }
cmp log.json run/RESULT.json
[[ $(fields log.json 'verified converged limited violations rounds history_frames final_rows history_sha256') == \
    "$(tab true true false 0 0 1 "$((np+cuts+extra))" "$(digest < run/HISTORY.tsv)")" ]] || die 'incomplete refit'
sha256sum --quiet -c inputs.sha256
fields log.json 'verified lower_bound packing_lower numerator denominator warm basis basis_used final_rows work verify_work'
find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
