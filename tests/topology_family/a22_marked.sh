#!/usr/bin/env bash
# Standalone d6 research replay. Select A22_ENGINE=python for the original
# antichain recurrence on both roots when GMP is unavailable.
set -euo pipefail
export LC_ALL=C
if (( $# < 1 || $# > 2 )); then
  echo "usage: $0 NEW_OUTPUT_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=$(realpath -e -- "${2:-$here/../../../ogi-phylo-results}")
certificates=$here/../../publication/A22-B22
mkdir -- "$1"
out=$(realpath -e -- "$1")
"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a22_marked_pack.cpp" -o "$out/pack"
engine=()
case ${A22_ENGINE:-fast} in
  fast)
    "${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a22_marked_fast.cpp" -lgmp -o "$out/fast"
    engine=(--engine "$out/fast") ;;
  python) ;;
  *) echo "A22_ENGINE must be python or fast" >&2; exit 2 ;;
esac
run_stage() {
  local name=$1
  shift
  python3 -B "$here/a22_marked${name}.py" "$@"
}
run_stage _control "$out/loose" --data "$data" >"$out/loose.log"
for arm in primary secondary; do
  terminal=36
  if [[ $arm == secondary ]]; then terminal=43; fi
  args=("$out/$arm" --terminal "$terminal" --data "$data" "${engine[@]}")
  run_stage "" "${args[@]}" >"$out/$arm.log"
  run_stage _bridge "${args[@]}" >"$out/$arm-bridge.log"
done
diff -qr "$out/primary" "$out/secondary"
run_stage _columns "$out/packing" --data "$data"
"$out/pack" < "$out/packing/columns.tsv" >"$out/packing/proposals.tsv"
run_stage _prices "$out" "$out/tables" --data "$data" >"$out/prices.log"
run_stage _check "$out" "$out/tables" "${engine[@]}" >"$out/check.log"
(cd "$out" && sha256sum --quiet -c "$certificates/d6-marked.sha256")
for f in "$out"/tables/d6-*.tsv; do cmp "$f" "$certificates/${f##*/}"; done
cat "$out/tables/d6-final.tsv"
