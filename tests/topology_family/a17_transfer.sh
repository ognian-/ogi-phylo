#!/usr/bin/env bash
# Replay six native d10 subdomain requests. No row enters the next round
# until both independent queues have reconstructed this round's receipts.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 TOOL NEW_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
export A14_DATA
A14_DATA=$(realpath -e -- "${3:-${A14_DATA:-$here/../../../ogi-phylo-results}}")
priority=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
mkdir -- "$out"
mkdir -- "$out/input" "$out/metrics"
check() {
  python3 -B "$here/a17_transfer.py" "$out" --data "$A14_DATA" "$@"
}
one() {
  local name=$1 step
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d10 "$step" "$out/$name" --transfer "$out/input/$name.tsv" \
      --priority "$priority" > "$out/metrics/$name.$step.json"
  done
  check --audit "$name"
}
for phase in 1 2 3; do
  check --issue "$phase"
  suffix=$phase
  if (( phase == 1 )); then suffix=''; fi
  one "mass$suffix" & left=$!
  one "chart$suffix" & right=$!
  result=0
  wait "$left" || result=1
  wait "$right" || result=1
  if (( result )); then exit 1; fi
done
check --tables "$out/tables"
(cd "$out" && sha256sum --quiet -c "$here/../../publication/A17-B17/d10-transfer.sha256")
