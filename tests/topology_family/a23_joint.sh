#!/usr/bin/env bash
# Supplemental d2 concentration replay. Always check prices and unconditional histograms.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR [FROZEN_PROFILE_DIR]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub=$repo/publication/A23-B23
data=$(realpath -e -- "$1")
export A14_DATA="$data"
unset A13_RUN R21_ARCHIVE
(cd "$repo" && sha256sum --quiet -c "$pub/joint-references.sha256")
(cd "$data" && sha256sum --quiet -c "$pub/joint-sources.sha256")
if (( $# == 2 )); then
  tool=$(realpath -e -- "${A23_JOINT_TOOL:?set A23_JOINT_TOOL to test_topology_family_joint_prices}")
  rectangle=$(realpath -e -- "${A23_RECT_TOOL:-$(dirname "$tool")/test_topology_family_joint_scores}")
fi
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a23_joint_small.py" | tee "$out/tiny.log"
while read -r digest file; do
  [[ $file =~ ^[0-9]+-[a-z_0-9-]+\.json$ ]]
  if (( $# == 3 )); then
    cp -- "$3/$file" "$out/"
    continue
  fi
  job=${file%.json}
  mode=${job#*-}
  box=${job%%-*}
  if [[ $mode == scalar ]]; then
    case "$box" in
      3|5) cp -- "$data/larch3-A21-B21.zMYXFzug/joint/$file" "$out/" ;;
      43|52|53|91|111) cp -- "$data/larch3-A22-B22.UlN4aieW/joint/$file" "$out/" ;;
      *) python3 -B "$here/a23_joint_run.py" "$data" "$out" "$box" >"$out/$job.log" ;;
    esac
  elif [[ $mode =~ ^[0-9]{4}$ ]]; then
    python3 -B "$here/a22_d2.py" "$rectangle" "$data" "$out" "$job" >"$out/$job.log"
  elif [[ $mode =~ ^[0-9]{2}-[0-9]$ ]]; then
    python3 -B "$here/a23_d2.py" "$tool" "$data" "$out" "$job" >"$out/$job.log"
  else
    python3 -B "$here/a23_joint_mixed.py" "$tool" "$data" "$out" "$job" --forced >"$out/$job.log"
  fi
done < "$pub/joint-histograms.sha256"
(cd "$out" && sha256sum --quiet -c "$pub/joint-histograms.sha256")
python3 -B "$here/a23_joint_report.py" "$data" "$out" | tee "$out/report.log"
(cd "$out" && sha256sum --quiet -c "$pub/joint-tables.sha256")
