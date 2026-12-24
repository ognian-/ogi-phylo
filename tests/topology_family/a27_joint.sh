#!/usr/bin/env bash
# A27 d2. Regenerate the named charts serially or validate a frozen acquisition.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
check=0
if [[ ${1:-} == --check ]]; then
  check=1
  shift
fi
if (( $# != 2 + check )); then
  echo "usage: $0 RESULTS_ROOT NEW_DIR | $0 --check RESULTS_ROOT NEW_DIR FROZEN_D2_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(cd -- "$here/../.." && pwd -P)
pub="$repo/publication/A27-B27"
data=$(realpath -e -- "$1")
export A14_DATA="$data"
unset A13_RUN R21_ARCHIVE
(cd "$repo" && sha256sum --quiet -c "$pub/d2-references.sha256")
(cd "$data" && sha256sum --quiet -c "$pub/d2-sources.sha256")
mkdir -- "$2"
out=$(realpath -e -- "$2")
python3 "$here/a27_joint_small.py" | tee "$out/small.log"
if (( check )); then
  frozen=$(realpath -e -- "$3")
  mkdir "$out/boost" "$out/choices" "$out/exchange"
  while read -r digest file; do
    [[ $file =~ ^((boost|choices|exchange)/)?[a-z0-9_-]+\.json$ ]]
    cp -- "$frozen/$file" "$out/$file"
  done <"$pub/d2-histograms.sha256"
else
  build=$(realpath -e -- "${A27_D2_BUILD:?set A27_D2_BUILD to the directory containing the two joint test tools}")
  python3 -u "$here/a27_joint_capture.py" "$data" "$out" | tee "$out/capture.log"
  python3 -u "$here/a27_joint_report.py" "$data" "$out" "$build" | tee "$out/profiles.log"
fi
(cd "$out" && sha256sum --quiet -c "$pub/d2-histograms.sha256")
python3 -u "$here/a27_joint_report.py" "$data" "$out" | tee "$out/report.log"
python3 "$here/a27_joint_witness.py" "$data" "$out"
(cd "$out" && sha256sum --quiet -c "$pub/d2-tables.sha256")
