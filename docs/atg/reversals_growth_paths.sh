#!/usr/bin/env bash
# Replay path discovery and cross-check endpoint-pair packs independently.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
N=$(realpath "${1:?reversals archive}")
out=${2:?fresh output folder}
mkdir -p "$out"
P=docs/atg
B=$N/branch
F=$(dirname "$N")/atg-futures.nXwQj86H
T=$(dirname "$N")/atg-repairs.F9LZ0XcE/signal/site629.txt
g++ -std=c++20 -O3 -march=native -fPIC -shared "$P/reversals_growth_paths.cpp" -o "$out/paths.so"
python -B "$P/reversals_growth_paths_test.py"
args=("$F" "$N" "$out/paths.so")
python -B "$P/reversals_growth_paths.py" "${args[@]}" "$out"
python -B "$P/reversals_growth_packing.py" "${args[@]}" "$out/full36.json" --input "$B/live"
python -B "$P/reversals_growth_packing.py" "${args[@]}" "$out/cords.json" --input "$B/live" --size 4
python -B "$P/reversals_growth_multisite.py" "${args[@]}" "$B/live" "$T" "$out/multi.json" --skip "$out/cords.json"
python -B "$P/reversals_growth_multisite.py" "${args[@]}" "$B/live" "$T" "$out/expand.json" --size 6 --skip "$out/cords.json" "$out/multi.json"
python -B "$P/reversals_branch_after.py" "$B/issued" "$B/certified.json" "$T" "$P/reversals_dual_witness.json" "$out/post.json" "$out/cords.json" "$out/multi.json" "$out/expand.json" --cases "$N/growth/cases.json"
if [[ ${3:-} != "full" ]]; then exit 0; fi
python -B "$P/reversals_growth_packing.py" "${args[@]}" "$out/wider.json" --input "$B/live" --skip "$out/cords.json" --size 9 --budget 2500
python -B "$P/reversals_growth_extra.py" "${args[@]}" "$B/live" "$F/growth/data.npz" "$out/extra.json" --skip "$out/cords.json" "$out/multi.json"
for j in 542 611; do
    python -B "$P/reversals_growth_union.py" "${args[@]}" "$B/live" "$out/union$j.json" --site "$j" --size 9 --skip "$out/cords.json" "$out/multi.json" "$out/expand.json"
done
