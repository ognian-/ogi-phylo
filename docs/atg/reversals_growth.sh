#!/usr/bin/env bash
# Execute from repository root with the ATG Python environment on PATH.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
F=$(realpath "${1:?previous futures archive}")
out=${2:?fresh output folder}
mkdir -p "$out"
P=docs/atg
B=$F/branch
D=$F/growth/data.npz
source_file=$F/split/final/source.pb
flags=(-std=c++20 -O3 -march=native -fPIC -shared)
g++ "${flags[@]}" "$P/reversals_growth.cpp" -o "$out/check.so"
python -B "$P/reversals_growth_test.py"
python -B "$P/reversals_growth.py" "$source_file" "$out/check.so" "$F/growth/mix.json" "$out/cases.json"
python -B "$P/reversals_growth_check.py" "$source_file" "$out/cases.json" "$B/d4.points" "$B"/d4.*.points
if [[ ${3:-} != "full" ]]; then exit 0; fi
g++ "${flags[@]}" "$P/reversals_growth_refine.cpp" -o "$out/r.so"
g++ "${flags[@]}" "$P/reversals_growth_extend.cpp" "$P/reversals_growth_closure.cpp" -o "$out/k.so"
python -B "$P/reversals_growth_probe.py" "$D" "$out/check.so" "$B" "$out/sync.json"
python -B "$P/reversals_growth_probe.py" "$D" "$out/check.so" "$B" "$out/unit.json" --strength 1
python -B "$P/reversals_growth_refine.py" "$D" "$out/r.so" "$B" "$out/refine"
python -B "$P/reversals_growth_partition.py" "$source_file" "$D" "$B" "$out/refine" "$out/supports.json"
python -B "$P/reversals_growth_chord.py" "$D" "$B" "$out/refine.npy"
python -B "$P/reversals_growth_xor.py" "$D" "$B" "$out/refine.npy"
python -B "$P/reversals_growth_closure.py" "$D" "$out/k.so" "$B" "$out/refine.npy" "$out/wide"
python -B "$P/reversals_growth_extend.py" "$D" "$out/k.so" "$B" "$out/refine.npy" "$out/x" --loops 5
python -B "$P/reversals_growth_loop.py" "$D" "$out/k.so" "$B" "$out/refine.npy" "$out/lp" --loops 2 --passes 4
python -B "$P/reversals_growth_loop.py" "$D" "$out/k.so" "$B" "$out/refine.npy" "$out/all" --full --loops 1 --passes 2
python -B "$P/reversals_growth_validate.py" "$source_file" "$out/check.so" "$B" "$out/supports.json" "$out/all"
