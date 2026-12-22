#!/usr/bin/env bash
# Combined A17 d6 replay and independent conditional witness checks.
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
  args=(--capacity --condition-probes --exact-marks --witnesses --distinguish --regions --overlaps)
  if [[ $mode == reroot ]]; then args+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${args[@]}" >"$out/$mode-$step.json"
  done
  python3 -B "$here/a17_stems.py" "$data" "$out" "$mode"
done
python3 -B "$here/a17_stems.py" "$data" "$out" summary
