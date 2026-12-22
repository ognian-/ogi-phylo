#!/usr/bin/env bash
# Each native request starts from the same A13 panel. Keep all receipts
# and charge full work separately to the three policies.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 TOOL NEW_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
pub=$here/../../publication/A16-B16
if (( $# == 3 )); then
  A14_DATA=$(realpath -e -- "$3")
  export A14_DATA
fi
priority=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
mkdir -- "$out"
mkdir -- "$out/metrics"
one() {
  local name=$1 request=${1%-*} step
  local -a opts=()
  case $name in
    *-up) opts+=(--reverse-delete);;
    *-meet) request=$name;;
  esac
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d10 "$step" "$out/$name" --transfer "$pub/d10-transfer-$request.tsv" \
      --priority "$priority" "${opts[@]}" > "$out/metrics/$name.$step.json"
  done
}
group() {
  local task rc=0
  local -a pids=()
  for task in "$@"; do one "$task" & pids+=("$!"); done
  for task in "${pids[@]}"; do wait "$task" || rc=1; done
  return "$rc"
}
group focus-down focus-up chart-down chart-up
group held-down held-up held-meet
group focus-meet chart-meet
group mass-meet more-meet cells-meet edge-meet
group cold-meet broaden-meet bridge-meet rare-meet
group nested-meet
