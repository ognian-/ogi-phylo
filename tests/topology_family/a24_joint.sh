#!/usr/bin/env bash
# Supplemental d2 counts from 97 boxes. Recheck every certificate in both modes.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR [FROZEN_PROFILE_DIR]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub=$repo/publication/A24-B24
data=$(realpath -e -- "$1")
export A14_DATA="$data"
unset A13_RUN R21_ARCHIVE
(cd "$repo" && sha256sum --quiet -c "$pub/d2-joint-references.sha256")
(cd "$data" && sha256sum --quiet -c "$pub/d2-joint-sources.sha256")
if (( $# == 2 )); then
  tool=$(realpath -e -- "${A24_JOINT_TOOL:?set A24_JOINT_TOOL to test_topology_family_joint_prices}")
  triple=$(realpath -e -- "${A24_CHAIN_TOOL:-$(dirname "$tool")/test_topology_family_joint_chain}")
fi
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a24_joint_small.py" | tee "$out/tiny.log"
while read -r digest file; do
  [[ $file =~ ^[0-9]+-[a-z_0-9-]+\.json$ ]]
  if (( $# == 3 )); then
    cp -- "$3/$file" "$out/"
    continue
  fi
  job=${file%.json}
  box=${job%%-*}
  if [[ $box == 91 && $job != 91-23-4-m ]]; then
    cp -- "$data/larch3-A23-B23.7YViPMG3/joint/$file" "$out/"
  elif [[ $job == *-scalar ]]; then
    python3 -B "$here/a23_joint_run.py" "$data" "$out" "$box" >"$out/$job.log"
  elif [[ $job =~ ^107-124-([0-9])$ ]]; then
    python3 -B "$here/a24_d2.py" "$triple" "$data" "$out" "${BASH_REMATCH[1]}" >"$out/$job.log"
  elif [[ $job =~ ^3-(124|347)- ]]; then
    python3 -B "$here/a24_joint_chain.py" "$data" "$out" "$tool" "$triple" "$job" 6480 >"$out/$job.log"
  elif [[ $job =~ ^(3|107)- ]]; then
    selected=$tool
    if [[ $job == 107-124-* ]]; then selected=$triple; fi
    python3 -B "$here/a24_joint_exchange.py" "$data" "$out" "$selected" "$job" >"$out/$job.log"
  else
    python3 -B "$here/a23_joint_mixed.py" "$tool" "$data" "$out" "$job" --forced >"$out/$job.log"
  fi
done < "$pub/d2-joint-histograms.sha256"
(cd "$out" && sha256sum --quiet -c "$pub/d2-joint-histograms.sha256")
python3 -B "$here/a24_joint_report.py" "$data" "$out" | tee "$out/report.log"
(cd "$out" && sha256sum --quiet -c "$pub/d2-joint-tables.sha256")
