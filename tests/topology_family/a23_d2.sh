#!/usr/bin/env bash
# Acquire and compare full, priced and forced charts or verify frozen outputs.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 TEST_TOPOLOGY_FAMILY_JOINT_PRICES NEW_DIR [RESULTS_ROOT] [FROZEN_D2_DIR]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
data=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
tables=$here/../../publication/A23-B23
(cd "$data" && sha256sum --quiet -c "$tables/d2-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a23_d2_small.py" "$tool" | tee "$out/small.log"
jobs=$(PYTHONPATH="$here" python3 -B -c \
  'from a23_d2_verify import JOBS, ARMS; print(*(j+a for j in JOBS for a in ARMS))')
read -r -a runs <<< "$jobs"
if (( $# == 4 )); then
  for job in "${runs[@]}"; do
    cp -- "$4/$job.json" "$4/$job"-work.json "$4/$job"-[0-9].in "$out/"
  done
else
  python3 -B "$here/a23_d2.py" "$tool" "$data" "$out" "${runs[@]}" | tee "$out/runs.log"
fi
python3 -B "$here/a23_d2_verify.py" "$data" "$out" "$out" | tee "$out/audit.log"
(cd "$out" && sha256sum --quiet -c "$tables/d2-ledgers.sha256")
