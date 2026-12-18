#!/usr/bin/env bash
# Run only after both interventions and their standalone checks have finished.
set -euo pipefail
export LC_ALL=C
if (( $# != 4 )); then
  echo 'usage: benchmark-r13-projections-audit.sh R12_ARCHIVE ATG_RESUME_ARCHIVE PAIRED_RUN NEW_DIR' >&2
  exit 1
fi
here=$(cd "$(dirname "$0")" && pwd)
table=$(realpath -e -- "$1/portfolio/historical_q.tsv")
old=$(realpath -e -- "$2/points/merged/bank.txt")
pair=$(realpath -e -- "$3")
(cd "$pair" && sha256sum --check SHA256SUMS)
mkdir -- "$4"
out=$(realpath -e -- "$4")
sources=("$pair/projections/run/HISTORY.tsv" "$table" "$old")
sha256sum -- "${sources[@]}" "$here/benchmark-r13-projections-audit.cpp" > "$out/inputs.sha256"
g++ -std=c++17 -O2 -Wall -Wextra "$here/benchmark-r13-projections-audit.cpp" -o "$out/check"
"$out/check" "${sources[@]}" > "$out/results.tsv"
(cd "$out" && sha256sum -- inputs.sha256 check results.tsv > SHA256SUMS)
cat "$out/results.tsv"
