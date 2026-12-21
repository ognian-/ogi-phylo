#!/usr/bin/env bash
# The four primary requests partition the 134 verified A13 descendants.
# The optionally selected follow-up revisits named boxes from A13.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )) || [[ $# == 3 && $3 != --bundles ]]; then
  echo "usage: $0 TOOL NEW_DIR [--bundles]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
pub=$here/../../publication/A15-B15
priority=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
mkdir -- "$out"
mkdir -- "$out/metrics"
one() {
  local name=$1 step
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d10 "$step" "$out/$name" --transfer "$pub/d10-transfer-$name.tsv" \
      --priority "$priority" > "$out/metrics/$name.$step.json"
  done
}
group() {
  local task rc=0
  local -a pids=()
  for task in "$@"; do one "$task" & pids+=("$!"); done
  for task in "${pids[@]}"; do wait "$task" || rc=1; done
  return "$rc"
}
group focus held next carry
if (( $# == 3 )); then group deep expand extra; fi
