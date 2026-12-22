#!/usr/bin/env bash
# Research pipeline. Keep forecast creation separate from child grading.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?seal|check|grade|reserve|cost|paid|mix RESULTS_ROOT A21_DIR MODES_DIR}")
a21=$(realpath "${3:?A21 archive}")
out=$(realpath -m "${4:?forecast directory}")
py=${PYTHON:-python3}
case $1 in
    seal) "$py" -B "$here/a21_modes.py" "$data" "$a21/proof/parents.tsv" "$out" ;;
    check|grade)
        "$py" -B "$here/a21_modes_checks.py"
        "$py" -B "$here/a21_modes_grade.py" "$1" "$data" "$a21" "$out"
        ;;
    reserve|cost|paid) "$py" -B "$here/a21_modes_reserve.py" "$1" "$data" "$a21" "$out" ;;
    mix) "$py" -B "$here/a21_modes_mix.py" "$a21" "$out" ;;
    *) exit 2 ;;
esac
