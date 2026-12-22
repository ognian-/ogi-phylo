#!/usr/bin/env bash
# Replay all queue receipts, then independently check the complete ledger.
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
  python3 -B "$here/a18_transfer.py" "$out" --data "$A14_DATA" "$@"
}
one() {
  local name=$1 step
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d10 "$step" "$out/$name" --transfer "$out/input/$name.tsv" \
      --priority "$priority" > "$out/metrics/$name.$step.json"
  done
  check --audit "$name"
}
check --issue
for group in "volume charts" "rank price" "blend jump" "project linear" "peak bare" "blocks"; do
  jobs=()
  for name in $group; do one "$name" & jobs+=("$!"); done
  result=0
  for pid in "${jobs[@]}"; do wait "$pid" || result=1; done
  if (( result )); then exit 1; fi
done
check --tables "$out/tables"
(cd "$out" && sha256sum --quiet -c "$here/../../publication/A18-B18/d10-transfer.sha256")
