#!/usr/bin/env bash
# Produce and verify matched probe-allowance sweeps. New directory only.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL NEW_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
mkdir -- "$out"
mkdir -- "$out/metrics"
one() {
  local mode=$1 n=$2 label=$1-$2
  local options=(--sweep "$mode" --pair-focus 99,107,109)
  if (( n )); then options+=(--probe-work "$n"); fi
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d2 "$step" "$out/$label" "${options[@]}" > "$out/metrics/$label.$step.json"
  done
}
series() {
  for n in 25000000 100000000 0; do one "$1" "$n"; done
}
tasks=()
for mode in balanced mass history largest signed; do
  series "$mode" &
  tasks+=("$!")
done
rc=0
for task in "${tasks[@]}"; do wait "$task" || rc=1; done
exit "$rc"
