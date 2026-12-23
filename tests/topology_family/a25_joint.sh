#!/usr/bin/env bash
# A25, d2. Regenerate profiles serially or validate a frozen acquisition.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR [FROZEN_D2_DIR]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub="$repo/publication/A25-B25"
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
else
  build=$(realpath -e -- "${A25_D2_BUILD:?set A25_D2_BUILD to the directory containing the three joint test tools}")
  cd "$here"
  python3 a24_d2_small.py "$build/test_topology_family_joint_chain" | tee "$out/a24.log"
  python3 a25_joint_small.py "$build/test_topology_family_joint_chain" | tee "$out/a25.log"
  python3 -u - "$data" "$out" "$build" <<'PY' | tee "$out/profiles.log"
from pathlib import Path
import sys
import a23_joint_mixed as pair
from a25_joint_profile import solve
from a25_joint_report import PAIRS,secondary
data,out,build = map(Path,sys.argv[1:])
for b, names in PAIRS.items():
    secondary(data,b,out,build/'test_topology_family_joint_scores')
    for name in ['00-0-m',*names.split()]:
        if b not in (3,5,52,53,91,111) or (b,name)==(3,'67-1-mx661_1171'):
            pair.solve(build/'test_topology_family_joint_prices',data,out,f'{b}-{name}',True)
for name in ['3-347-1-121-0','3-347-2-121-0','107-12-4-11-3','107-124-1-114-7']:
    solve(data,out,build,name,8050)
PY
fi
(cd "$out" && sha256sum --quiet -c "$pub/d2-histograms.sha256")
cd "$here"
python3 a25_joint_direction.py "$data" "$out" | tee "$out/physical.log"
python3 a25_joint_report.py "$data" "$out" | tee "$out/report.log"
(cd "$out" && sha256sum --quiet -c "$pub/d2-tables.sha256")
