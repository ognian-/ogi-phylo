#!/usr/bin/env bash
# All 35 omission prices, then exact contraction in every surviving box.
set -euo pipefail
tool=$(realpath -e -- "$1")
out=$2
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
data=${A14_DATA:-$here/../../../ogi-phylo-results}
prior=${A13_RUN:-$data/larch3-A13-B13.Qmik1IPg/run}
mkdir -p "$out"
menu=$(awk -F '\t' 'NR>1 && !$5 && !$6 {print $1"/"$2}' "$prior/plan-d2/common.tsv" | paste -sd, -)
for op in produce verify; do
  "$here/a14_case.sh" "$tool" d2 "$op" "$out/all" --blocks --interfaces \
    --local-focus 107 --priority "$menu" > "$out/$op.json"
done
python3 -B "$here/a15_d2.py" "$data" "$out/all"
