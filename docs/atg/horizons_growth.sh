#!/usr/bin/env bash
# Re-run discovery on the challenge vectors, including the independent replay.
set -euo pipefail
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
scripts=$(cd "$(dirname "$0")" && pwd)
prev=$(realpath "${1:?reversals study}")
current=$(realpath "${2:?horizons study}")
mkdir -p "${3:?output directory}"
out=$(realpath "$3")
source_dir=$prev/branch/issued
export PYTHONPATH=$scripts
g++ -O3 -march=native -std=c++20 -shared -fPIC "$scripts/reversals_growth_paths.cpp" -o "$out/base.so"
g++ -O3 -march=native -std=c++20 -shared -fPIC "$scripts/horizons_growth.cpp" -o "$out/k.so"
python -B "$scripts/horizons_growth.py" "$prev" "$out/base.so" "$out/start.npz"
python -B "$scripts/horizons_growth_close.py" "$out/start.npz" "$out/k.so" "$out/direct" --steps 3
python -B "$scripts/horizons_growth_seed.py" "$out/start.npz" "$out/k.so" "$out/boot" --ids 57
python -B "$scripts/horizons_growth_reduce.py" "$out/start.npz" "$out/method.json" "$out/direct" "$out/boot"
cmp "$out/method.json" "$scripts/horizons_growth_witness.json"
python -B "$scripts/horizons_growth_hidden.py" "$source_dir" "$out/start.npz" "$out/hidden.json"
if [[ ${4:-} != transfer ]]; then exit 0; fi

run_growth_panel() {
    local prefix=$1
    local points=$2
    python -B "$scripts/horizons_growth.py" "$prev" "$out/base.so" "$prefix.npz" --input "$points"
    python -B "$scripts/horizons_growth_seed.py" "$prefix.npz" "$out/k.so" "$prefix" --steps 4
    python -B "$scripts/horizons_growth_reduce.py" "$prefix.npz" "$prefix-check.json" "$prefix"
    python -B "$scripts/horizons_growth_transfer.py" "$source_dir" "$points" "$prefix-valid.json" "$prefix-check.json" --self-check
}

run_growth_panel "$out/test" "$current/branch/test"
for panel in hot search; do
    run_growth_panel "$out/$panel" "$current/growth/$panel"
done
python -B "$scripts/horizons_growth_transfer.py" "$source_dir" "$prev/branch/remaining" "$out/all.json" "$out/method.json" "$out"/{test,search,hot}-check.json
for panel in late other e5; do
    python -B - "$current/branch" "$out" "$panel" <<'PY'
import json,sys
from pathlib import Path
from stitches_growth_grade import chunks
from construct_records_bank import wire
branch,out=map(Path,sys.argv[1:3])
name=sys.argv[3]
grade=json.loads((out/'all.json').read_bytes())
ids=json.loads((branch/'roster.json').read_bytes())[name]
fixed=set(grade['unpaid']).union(*(map(int,m) for m in grade['hits']))
x=chunks(branch/name)[[i for i,k in enumerate(ids) if k not in fixed]]
(out/(name+'-left.points')).write_bytes(wire(x))
PY
    run_growth_panel "$out/$panel-left" "$out/$panel-left"
done
