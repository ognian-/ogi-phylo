#!/usr/bin/env bash
# Research harness only. Use a fresh output directory to regenerate.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?STAGE RESULTS_ROOT A23_DIR MODES_DIR}")
a23=$(realpath "${3:?A23 archive}")
out=$(realpath -m "${4:?forecast directory}")
py=${PYTHON:-python3}
inputs=("$data" "$a23" "$out")
opts=()
if [[ "${A23_REFIT:-0}" == 1 ]]; then opts+=(--fit); fi
if [[ "$1" == hidden || "$1" == check ]]; then
    "${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -O3 "$here/a23_modes_triangles.cpp" -o "$out/triangles"
fi
case "$1" in
    seal)
        for view in base matched ; do
            "$py" -B "$here/a23_modes_views.py" "${inputs[@]}" "$view"
        done
        "$py" -B "$here/a23_modes.py" "${inputs[@]}"
        ;;
    check)
        "$py" -B "$here/a23_modes_checks.py" "${inputs[@]}"
        "$py" -B "$here/a23_modes_oracle_checks.py" "$out/triangles"
        ;;
    aux|siblings)
        if [[ "$1" == siblings ]]; then opts+=(--siblings); fi
        "$py" -B "$here/a23_modes_aux.py" "${inputs[@]}" "${opts[@]}" --workers "${A23_WORKERS:-1}"
        ;;
    fresh|need|hidden)
        if [[ "$1" == hidden ]]; then opts+=("$out/triangles"); fi
        "$py" -B "$here/a23_modes_$1.py" "${inputs[@]}" "${opts[@]}"
        ;;
    grade|cycles|report)
        "$py" -B "$here/a23_modes_$1.py" "${inputs[@]}"
        ;;
    dormant)
        for phase in build grade; do
            "$py" -B "$here/a23_modes_dormant.py" "$phase" "${inputs[@]}"
        done
        ;;
    *) exit 2 ;;
esac
