#!/usr/bin/env bash
# Execute from a frozen archive with the previous results beside it.
set -euo pipefail
H=$(realpath "$1")
base=$(dirname "$H")
scratch=$(mktemp -d "$base/horizon-replay.XXXXXXXX")
printf 'Retained replay in %s\n' "$scratch"
cd "$(dirname "$0")"
ln -s "$H/branch" "$scratch/branch"
D="$scratch/signal"
mkdir "$D"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
flags=(-std=c++20 -Wall -Wextra -Werror -O3 -march=native)
g++ "${flags[@]}" horizons_signal.cpp -o "$D/split"
for binary in refine radius; do
  g++ "${flags[@]}" "horizons_signal_$binary.cpp" -o "$D/$binary"
done
for binary in soft gate; do
  g++ "${flags[@]}" -fPIC -shared "horizons_signal_$binary.cpp" -o "$D/$binary.so"
done
python horizons_signal_setup.py "$scratch"
python horizons_signal_setup.py "$scratch" --extra search.points exception.points other.points test.points e5.points
python horizons_signal_run.py "$D" 57 12 13 34 48 52 53 1 18 24 39 41 49 54
python horizons_signal_run.py "$D" --quick search-{0..3} exception-0 other-{0..14} test-{0..63} e5-{0..63}
python horizons_signal_physical.py "$scratch" 57 12 34 48 52
python horizons_signal_search.py "$scratch" {57,12,34,48,52}-{menu,forced}
python horizons_signal_anchors.py "$scratch"
python horizons_signal_chart.py "$scratch"
python horizons_signal_radius.py "$scratch"
python horizons_signal_verify.py "$scratch"
for report in anchors.json chart.json radius.json; do
    cmp "$D/$report" "$H/signal/$report"
done
for f in "$D"/*.in "$D"/*.sol.json "$D"/*.closed.json; do
    cmp "$f" "$H/signal/$(basename "$f")"
done
if [[ "${2-}" = broad ]]; then
    python horizons_signal_gate.py "$scratch" all
    python horizons_signal_radius.py "$scratch" --broad
    cmp "$D/broad.json" "$H/signal/broad.json"
    cmp "$D/all.gate" "$H/signal/all.gate"
fi
if [[ "${2-}" = broad ]]; then
    python horizons_signal_broad.py "$scratch"
    python horizons_signal_extra.py "$scratch"
    python horizons_signal_summary.py "$scratch"
    cmp "$D/deferred.json" "$H/signal/deferred.json"
fi
