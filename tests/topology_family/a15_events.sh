#!/usr/bin/env bash
# Produce, verify and compare both event arms against pinned A14 premises.
set -euo pipefail
export LC_ALL=C
if (( $# != 3 )); then
  echo "usage: $0 TOOL A14_REPLAY NEW_OUTPUT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
prior=$(realpath -e -- "$2")
mkdir -- "$3"
out=$(realpath -e -- "$3")
for mode in reroot palette; do
  opts=(--regions --overlaps)
  if [[ $mode == reroot ]]; then opts+=(--reroot); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d6 "$step" "$out/$mode" "${opts[@]}" >"$out/$mode-$step.json"
  done
done
python3 -B "$here/a15_events.py" "$prior" "$out" "$out" --data "${A14_DATA:-$here/../../../ogi-phylo-results}"
