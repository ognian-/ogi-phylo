#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: fit R15 CPU PLAN ARM NEW_DIR' >&2; exit 1; }
e=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
plan=$(realpath -e -- "$3")
arm=$4
bin=$e/final/install/bin/larch3
parent=$e/contact/mixed/run
fields(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
taskset -cp "$2" $$ >/dev/null
(cd -- "$plan"; sha256sum --quiet -c catalog.sha256 inputs.sha256
    if [[ $arm != all ]]; then sha256sum --quiet -c choices.sha256; fi)
mkdir -- "$5"
cd -- "$5"
sha256sum -- "$bin" "$parent"/{proof.txt,source.pb,discovery.bin,RESULT.json} \
  "$plan"/{offers.tsv,"$arm".txt} "$here"/{benchmark-r15-prices-export.cpp,benchmark-r16-forecast-fit.sh,benchmark-r13-forecast-data.hpp,bench-json.awk} > inputs.sha256
"${CXX:-g++}" -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r15-prices-export.cpp" -o export
./export "$plan/offers.tsv" 2 "$plan/$arm.txt" expanded.bank map.tsv > extent.tsv
read -r np cuts extra candidates <extent.tsv
[[ $(fields "$parent/RESULT.json" 'final_rows') == "$((np+cuts))" ]]
cmd=(taskset -c "$2" env PATH=/nonexistent "$bin" refit --fast --history --resume "$parent"
     --append "$PWD/expanded.bank" --work 400000000000 --verify-work 100000000000 --seconds 3600
     --memory-mib 4096 --out "$PWD/run")
{ printf '%q ' "${cmd[@]}"; echo; } > command
"${cmd[@]}" > log.json 2> error || { cat error >&2; exit 1; }
cmp log.json run/RESULT.json
[[ $(fields log.json 'verified converged limited violations rounds history_frames final_rows history_sha256') == \
   "$(printf 'true\ttrue\tfalse\t0\t0\t1\t%s\t%s' "$((np+cuts+extra))" "$(sha256sum < run/HISTORY.tsv|cut -d' ' -f1)")" ]]
mkdir replay
cp run/{proof.txt,source.pb} replay/
env PATH=/nonexistent "$bin" verify --certificate replay --seconds 1200 --verify-work 100000000000 --memory-mib 4096 > replay.json
[[ $(fields replay.json 'verified lower_bound upper_bound') == "$(fields log.json 'verified lower_bound upper_bound')" ]]
sha256sum --quiet -c inputs.sha256
fields log.json 'verified lower_bound packing_lower numerator denominator warm basis basis_used final_rows work verify_work'
find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
