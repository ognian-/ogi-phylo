#!/usr/bin/env bash
# Standalone experiment. Uses the pinned A20 and A22 d6 data.
set -euo pipefail
export LC_ALL=C
if (( $# < 1 || $# > 2 )); then
  echo "usage: $0 NEW_OUTPUT_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
certificates=$here/../../publication/A23-B23
mkdir -- "$1"
out=$(realpath -e -- "$1")
mkdir -- "$out/next" "$out/transfer"
build() {
  "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$@"
}
build "$here/a22_marked_fast.cpp" -lgmp -o "$out/fast"
build "$here/a23_marked_pack.cpp" -o "$out/pack"
build -fPIC -shared "$here/a23_marked_response.cpp" -o "$out/libpair.so"

run_stage() {
  local name=$1
  shift
  python3 -B "$here/a23_marked_${name}.py" "$@"
}
acquire() {
  local folder=$1
  shift
  run_stage input "$folder/source" "$folder/control" --data "$data" \
    --acquire --engine "$out/fast" "$@" >"$folder/control.log"
}
pair() {
  local folder=$1 arm=$2
  shift 2
  run_stage pair "$out/libpair.so" "$folder/source" "$folder/$arm" "$@" >"$folder/$arm.log"
}

run_stage cells "$out/packing" --data "$data" --engine "$out/pack"
acquire "$out"
pair "$out" clip --clip
pair "$out" full
pair "$out" clip34 --boxes 34 --clip
pair "$out" full34 --boxes 34
pair "$out" clip5 --budget 5 --clip
pair "$out" full5 --budget 5
pair "$out" wt34 --boxes 34 --budget 5 --weights 3 1 --clip

acquire "$out/next" --expand
boxes=(125 126 134 157 158 204 205 206 214 216)
pair "$out/next" clip5 --budget 5 --boxes "${boxes[@]}" --clip
pair "$out/next" full5 --budget 5 --boxes "${boxes[@]}"
pair "$out" swap --budget 5 --clip --reverse
pair "$out/next" swap --budget 5 --boxes "${boxes[@]}" --clip --reverse
acquire "$out/transfer" --transfer

run_stage prices "$out" "$out/tables" --data "$data" >"$out/prices.log"
run_stage check "$out/libpair.so" "$out" "$out/tables" --data "$data" >"$out/check.log"
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$out"/tables/d6-*.tsv; do cmp "$f" "$certificates/${f##*/}"; done
cat "$out/check.log" "$out/tables/d6-final.tsv"
