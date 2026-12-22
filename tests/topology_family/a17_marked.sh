#!/usr/bin/env bash
# Produce, verify and independently check the full d6 capacity panels.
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
for mode in palette reroot; do
  opts=(--regions --distinguish --overlaps --exact-marks --capacity)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${opts[@]}" >"$out/$mode-$step.json"
  done
  python3 -B "$here/a17_marked.py" "$mode" "$out/$mode" "$out/check" \
      --data "${A14_DATA:-$here/../../../ogi-phylo-results}" >"$out/$mode-audit.log"
  for f in "d6-capacity-$mode.tsv" "d6-capacity-boxes-$mode.tsv"; do
    cmp "$out/check/$f" "$here/../../publication/A17-B17/$f"
  done
done
"$here/a17_marked_controls.sh" "$tool" "$out"
