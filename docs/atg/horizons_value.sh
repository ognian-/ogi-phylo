#!/usr/bin/env bash
# Verify the archived paired interventions and all frozen value forecasts.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
H=$(realpath "${1:-../ogi-phylo-results/atg-horizons.MyeWrJQf}")
tool=docs/atg/horizons_value
python -B "${tool}_test.py"
python -B "${tool}_fit.py" "$H" --check
python -B "${tool}_lock.py" "$H" --check
for horizon in short long; do
    args=()
    if [[ $horizon == long ]]; then args=(--long); fi
    python -B "${tool}_open.py" "$H" --check "${args[@]}"
    python -B "${tool}_grade.py" "$H" --check "${args[@]}"
    python -B "${tool}_native.py" "$H" native_stop --check "${args[@]}"
done
python -B "${tool}_turns.py" "$H" --check
python -B "${tool}_guard.py" "$H" --check
python -B "${tool}_paired.py" "$H" --check
python -B "${tool}_fork.py" "$H" --check
