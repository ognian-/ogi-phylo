#!/usr/bin/env bash
# Standalone d6 replay. The frozen path runs both independent checks.
set -euo pipefail
export LC_ALL=C
mode=full
if [[ ${1:-} == --check ]]; then mode=frozen; shift; fi
if (( $# < 1 || $# > 2 )); then
  echo "usage: $0 [--check] OUTPUT_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
certificates=$here/../../publication/A24-B24
if [[ $mode == full ]]; then mkdir -- "$1"; fi
out=$(realpath -e -- "$1")
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
compile() {
  "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$1" -lgmp -o "$2"
}
run_stage() {
  local name=$1
  shift
  python3 -B "$here/a24_marked_${name}.py" "$@"
}
compile "$here/a24_marked_fast.cpp" "$build/or"
if [[ $mode == full ]]; then
  compile "$here/a22_marked_fast.cpp" "$build/fast"
  mkdir -- "$out/transfer"
  run_stage input "$out" --data "$data" --engine "$build/fast" >"$out/control.log"
  run_stage panel "$out/panel" --data "$data" >"$out/panel.log"
  run_stage engine "$out/exact" --root "$out/panel" --engine "$build/or" >"$out/exact.log"
  run_stage input "$out/transfer" --data "$data" --engine "$build/fast" --extend >"$out/transfer/control.log"
  run_stage axis "$out" "$out/probe" "$build/or" --data "$data" >"$out/probe.log"
  run_stage axis "$out" "$out/probe" "$build/or" --data "$data" --deepen >"$out/deeper.log"
  run_stage axis "$out" "$out/follow" "$build/or" --data "$data" --follow >"$out/follow.log"
  run_stage axis "$out" "$out/follow" "$build/or" --data "$data" --follow --deepen >>"$out/follow.log"
  run_stage prices "$out" "$out/tables" --data "$data" >"$out/prices.log"
fi
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$out"/tables/d6-*.tsv; do cmp "$f" "$certificates/${f##*/}"; done
run_stage check "$out" "$build/or"
run_stage audit "$out" --data "$data"
cat "$out/tables/d6-final.tsv"
