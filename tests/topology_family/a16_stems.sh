#!/usr/bin/env bash
# Produce and replay the d6 retained-menu experiments without the A16 marks.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL OUTPUT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data=${A14_DATA:-$here/../../../ogi-phylo-results}
tool=$1 out=$2
mkdir -p "$out"
for mode in palette reroot; do
  args=(--regions --distinguish --overlaps --witnesses)
  if [[ $mode == reroot ]]; then args+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${args[@]}" >"$out/$mode-$step.json"
  done
  python3 -B "$here/a16_stems.py" "$data" "$out/$mode" --full --workers "${A16_AUDIT_WORKERS:-4}"
done
python3 -B "$here/a16_stem_summary.py" "$out" "$out"
