#!/usr/bin/env bash
# Post-forecast experiment. Run in a new directory or append to a14_sweep.sh outputs.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL SWEEP_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
data=${A14_DATA:-$here/../../../ogi-phylo-results}
prior=${A13_RUN:-$data/larch3-A13-B13.Qmik1IPg/run}
mkdir -p -- "$out/metrics"
one() {
  local mode=$1
  shift
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d2 "$step" "$out/$mode" "$@" > "$out/metrics/$mode.$step.json"
  done
}
one amended --sweep amended --pair-focus 99,107
one complete --sweep complete --pair-focus 99,107
one 908 --blocks --priority 908/2
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
one all --blocks --priority "$menu"
