#!/usr/bin/env bash
# A26 d2. Regenerate all response charts serially or validate a frozen acquisition.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR [FROZEN_D2_DIR]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub="$repo/publication/A26-B26"
data=$(realpath -e -- "$1")
export A14_DATA="$data"
unset A13_RUN R21_ARCHIVE
(cd "$repo" && sha256sum --quiet -c "$pub/d2-references.sha256")
(cd "$data" && sha256sum --quiet -c "$pub/d2-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
if (( $# == 3 )); then
  frozen=$(realpath -e -- "$3")
  while read -r digest file; do
    [[ $file =~ ^[a-z0-9_-]+\.json$ ]]
    cp -- "$frozen/$file" "$out/"
  done <"$pub/d2-histograms.sha256"
  python3 "$here/a26_joint_small.py" | tee "$out/small.log"
else
  build=$(realpath -e -- "${A26_D2_BUILD:?set A26_D2_BUILD to the directory containing the two joint test tools}")
  cd "$here"
  python3 a26_joint_small.py "$build/test_topology_family_joint_chain" | tee "$out/small.log"
  python3 -u - "$data" "$out" "$build" <<'PY' | tee "$out/profiles.log"
from pathlib import Path
import sys
from a26_joint_profile import solve
from a26_joint_report import cases
data,out,build = map(Path,sys.argv[1:])
for name in cases():
    solve(data,out,build,name,6050)
PY
fi
(cd "$out" && sha256sum --quiet -c "$pub/d2-histograms.sha256")
cd "$here"
python3 a26_joint_witness.py "$data" "$out"
python3 a26_joint_fan.py "$data" "$out" | tee "$out/fan.log"
python3 -u a26_joint_report.py "$data" "$out" | tee "$out/report.log"
(cd "$out" && sha256sum --quiet -c "$pub/d2-tables.sha256")
