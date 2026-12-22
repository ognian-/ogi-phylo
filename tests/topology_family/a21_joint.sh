#!/usr/bin/env bash
# Supplemental d2 experiment. Optional frozen profile inputs skip the expensive transforms.
set -euo pipefail
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR [FROZEN_PROFILE_DIR]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub=$repo/publication/A21-B21
data=$(realpath -e -- "$1")
export A14_DATA="$data"
unset A13_RUN R21_ARCHIVE
(cd "$repo" && sha256sum --quiet -c "$pub/joint-references.sha256")
(cd "$data" && sha256sum --quiet -c "$pub/joint-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 -B "$here/a21_joint_small.py" | tee "$out/tiny.log"
if (( $# == 3 )); then
  cp -- "$3"/{3,5}-{3-3,scalar}.json "$3"/3-{4-3,2-4}.json "$out"
else
  python3 -B "$here/a21_joint_run.py" "$data" "$out" pair > "$out/run.log"
  python3 -B "$here/a21_joint_run.py" "$data" "$out" scalar > "$out/scalar.log"
  python3 -B "$here/a21_joint_run.py" "$data" "$out" extend > "$out/prune.log"
  python3 -B "$here/a21_joint_run.py" "$data" "$out" corner > "$out/reverse.log"
fi
(cd "$out" && sha256sum --quiet -c "$pub/joint-histograms.sha256")
python3 -B "$here/a21_joint_report.py" "$data" "$out" --complete | tee "$out/report.log"
(cd "$out" && sha256sum --quiet -c "$pub/joint-tables.sha256")
