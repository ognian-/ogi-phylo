#!/usr/bin/env bash
# Fresh native run or replay of the archived histogram inputs and exact counts.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 TEST_TOPOLOGY_FAMILY_JOINT_SCORES NEW_DIR [RESULTS_ROOT] [FROZEN_D2_DIR]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
data=$(realpath -e -- "${3:-$here/../../../ogi-phylo-results}")
tables=$here/../../publication/A22-B22
(cd "$data" && sha256sum --quiet -c "$tables/d2-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a22_d2_small.py" "$tool" | tee "$out/small.log"
jobs=(3-1243 3-1224 5-1233 53-1243 52-1243 91-2343 91-2352)
if (( $# == 4 )); then
  for job in "${jobs[@]}" 5-1233-full; do
    cp -- "$4/$job.json" "$4/$job"-work.json "$4/$job"-[0-9].in "$out/"
  done
else
  python3 -B "$here/a22_d2.py" "$tool" "$data" "$out" "${jobs[@]}" | tee "$out/runs.log"
  python3 -B "$here/a22_d2.py" "$tool" "$data" "$out" 5-1233 --full | tee -a "$out/runs.log"
fi
python3 -B "$here/a22_d2_verify.py" "$data" "$out" "$out" | tee "$out/audit.log"
(cd "$out" && sha256sum --quiet -c "$tables/d2-ledgers.sha256")
