#!/usr/bin/env bash
# Produce, verify and independently audit both native d6 proof panels.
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
receipts="$here/../../publication/A19-B19"
for mode in palette reroot; do
  opts=(--regions --distinguish --overlaps --exact-marks --capacity --mixed --winning)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${opts[@]}" >"$out/$mode-$step.json"
  done
  python3 -B "$here/a19_marked.py" "$mode" "$out/$mode" "$out/tables" --data "$data" \
    >"$out/$mode-audit.log"
done
python3 -B "$here/a19_marked_ties.py" "$out/tables" --data "$data" \
  --strassen "${STRASSEN_ARTIFACTS:-$here/../../../strassen/artifacts}"
(cd "$out" && sha256sum --quiet -c "$receipts/d6-marked.sha256")
for f in "$out"/tables/d6-*.tsv; do cmp "$f" "$receipts/${f##*/}"; done
"$here/a19_marked_controls.sh" "$tool" "$out"
