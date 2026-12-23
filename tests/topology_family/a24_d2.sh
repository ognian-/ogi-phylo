#!/usr/bin/env bash
# Compute the three-mark chain or audit the frozen native ledgers.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 TEST_TOPOLOGY_FAMILY_JOINT_CHAIN NEW_DIR [RESULTS_ROOT] [FROZEN_D2_DIR]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
data=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
tables=$here/../../publication/A24-B24
(cd "$data" && sha256sum --quiet -c "$tables/d2-chart-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a24_d2_small.py" "$tool" | tee "$out/small.log"
maximum=2
jobs=(107-4-0)
prices=(-1)
for ((i=0; i<=maximum; ++i)); do
    jobs+=("107-124-$i")
    prices+=("$i")
done
if (( $# == 4 )); then
  for job in "${jobs[@]}"; do
    cp -- "$4/$job.json" "$4/$job"-work.json "$4/$job.in" "$out/"
  done
else
  python3 -B "$here/a24_d2.py" "$tool" "$data" "$out" "${prices[@]}" | tee "$out/runs.log"
fi
python3 -B "$here/a24_d2_verify.py" "$data" "$out" "$out" "$maximum" | tee "$out/audit.log"
(cd "$out" && sha256sum --quiet -c "$tables/d2-chart.sha256")
