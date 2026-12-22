#!/usr/bin/env bash
# Produce, verify and independently check both d6 mixed panels.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL NEW_OUTPUT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
data=${A14_DATA:-$here/../../../ogi-phylo-results}
receipts="$here/../../publication/A18-B18"
for mode in palette reroot; do
  opts=(--regions --distinguish --overlaps --exact-marks --capacity --mixed)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${opts[@]}" >"$out/$mode-$step.json"
  done
  python3 -B "$here/a18_marked.py" "$mode" "$out/$mode" "$out/check" --data "$data" \
    >"$out/$mode-audit.log"
  python3 -B "$here/a18_marked_check.py" "$mode" "$out/$mode" "$out/check" --data "$data" \
    >"$out/$mode-bounds.log"
  for f in "d6-mixed-$mode.tsv" "d6-mixed-boxes-$mode.tsv"; do
    cmp "$out/check/$f" "$receipts/$f"
  done
done
(cd "$out" && sha256sum --quiet -c "$receipts/d6-mixed.sha256")
"$here/a18_marked_controls.sh" "$tool" "$out"
