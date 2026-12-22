#!/usr/bin/env bash
# Produce, verify and audit the d6 third and fourth moment panels.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )) || [[ ${3:-} != "" && ${3:-} != --palette ]]; then
  echo "usage: $0 TOOL NEW_OUTPUT_DIR [--palette]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
case ${A20_SHAPES:-all} in
  all) scope=() ;;
  original) scope=(--original-only) ;;
  *) echo "A20_SHAPES must be all or original" >&2; exit 2 ;;
esac
mkdir -- "$2"
out=$(realpath -e -- "$2")
data=${A14_DATA:-$here/../../../ogi-phylo-results}
receipts="$here/../../publication/A20-B20"
"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "$here/a20_marked_shapes.cpp" -o "$out/shapes"
modes=(reroot)
if [[ ${3:-} == --palette ]]; then modes+=(palette); fi
for mode in "${modes[@]}"; do
  opts=(--regions --distinguish --overlaps --exact-marks --capacity --mixed --winning --fourth)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${opts[@]}" >"$out/$mode-$step.json"
  done
  python3 -B "$here/a20_marked.py" "$mode" "$out/$mode" "$out/tables" --data "$data" \
    --shapes "$out/shapes" "${scope[@]}" >"$out/$mode-audit.log"
done
(cd "$out" && sha256sum --quiet -c "$receipts/d6-fourth.sha256")
for f in "$out"/tables/d6-*-reroot.tsv; do cmp "$f" "$receipts/${f##*/}"; done
"$here/a20_marked_controls.sh" "$tool" "$out"
