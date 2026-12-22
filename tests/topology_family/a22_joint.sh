#!/usr/bin/env bash
# Full regeneration uses A21 profiles or an optional native kernel for paired charts.
# The shorter replay checks all input hashes and verifies both sides of each LP.
set -euo pipefail
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR [FROZEN_PROFILE_DIR]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub=$repo/publication/A22-B22
data=$(realpath -e -- "$1")
export A14_DATA="$data"
unset A13_RUN R21_ARCHIVE
(cd "$repo" && sha256sum --quiet -c "$pub/joint-references.sha256")
(cd "$data" && sha256sum --quiet -c "$pub/joint-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a22_joint_small.py" | tee "$out/tiny.log"
while read -r digest file; do
  [[ $file =~ ^[0-9]+-(scalar|trim52|[0-9]{4})\.json$ ]]
  if (( $# == 3 )); then
    cp -- "$3/$file" "$out/"
    continue
  fi
  job=${file%.json}
  mode=${job#*-}
  if [[ $mode == trim52 ]]; then
    options=()
    if [[ -n ${A22_JOINT_TOOL:-} ]]; then options=("$A22_JOINT_TOOL"); fi
    python3 -B "$here/a22_joint_trim.py" "$data" "$out" 5 "${options[@]}" > "$out/$job.log"
  elif [[ $mode == scalar || -z ${A22_JOINT_TOOL:-} ]]; then
    python3 -B "$here/a22_joint_run.py" "$data" "$out" "${job%-*}" "$mode" > "$out/$job.log"
  else
    python3 -B "$here/a22_d2.py" "$A22_JOINT_TOOL" "$data" "$out" "$job" > "$out/$job.log"
  fi
done < "$pub/joint-histograms.sha256"
(cd "$out" && sha256sum --quiet -c "$pub/joint-histograms.sha256")
options=()
if (( $# == 3 )); then
  options=(--receipts "$pub")
fi
python3 -B "$here/a22_joint_report.py" "$data" "$out" "${options[@]}" | tee "$out/report.log"
(cd "$out" && sha256sum --quiet -c "$pub/joint-tables.sha256")
