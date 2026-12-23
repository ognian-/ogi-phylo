#!/usr/bin/env bash
# A24 compatibility forecasts and exact signed pricing. All stages are offline.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?STAGE RESULTS_ROOT DEST}")
out=$(realpath -m "${3:?output directory}")
py=${PYTHON:-python3}
workers=${A24_WORKERS:-1}
mkdir -p "$out"
case "$1" in
    inputs)
        "$py" -B "$here/a24_modes_inputs.py" "$data" "$out"
        ;;
    seal)
        "${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -O3 "$here/a24_modes_predict.cpp" -o "$out/predict"
        "$py" -B "$here/a24_modes.py" "$out" "$out/predict" --workers "$workers"
        ;;
    check)
        "${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -O2 "$here/a24_modes_exact.cpp" -o "$out/exact"
        "$py" -B "$here/a24_modes_checks.py" "$out"
        ;;
    exact)
        "$py" -B "$here/a24_modes_exact.py" "$out" "$out/exact" --workers "$workers"
        ;;
    prices|compact)
        opts=()
        if [[ "${A24_REFIT:-0}" == 1 ]]; then
            opts+=(--generate)
            py=${A24_FIT_PYTHON:-$py}
        fi
        if [[ "$1" == prices ]]; then opts+=(--workers "$workers"); fi
        "$py" -B "$here/a24_modes_$1.py" "$data" "$out" "${opts[@]}"
        ;;
    report)
        "$py" -B "$here/a24_modes_counts.py" "$out"
        "$py" -B "$here/a24_modes_report.py" "$data" "$out"
        ;;
    *) exit 2 ;;
esac
