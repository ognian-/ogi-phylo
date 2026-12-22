#!/usr/bin/env bash
# Research forecasts. Use a fresh directory for seal.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?seal|check|grade|matched|paired|paid|calibrate|drop|frontier RESULTS_ROOT A22_DIR MODES_DIR}")
a22=$(realpath "${3:?A22 archive}")
out=$(realpath -m "${4:?forecast directory}")
py=${PYTHON:-python3}
case $1 in
    seal) "$py" -B "$here/a22_modes.py" "$data" "$a22/proof/parents.tsv" "$out" ;;
    check|grade|matched)
        "$py" -B "$here/a22_modes_checks.py"
        "$py" -B "$here/a22_modes_grade.py" "$1" "$data" "$a22" "$out"
        ;;
    paired|paid|calibrate|drop) "$py" -B "$here/a22_modes_$1.py" "$data" "$a22" "$out" ;;
    frontier) "$py" -B "$here/a22_modes_frontier.py" "$a22" "$out" ;;
    *) exit 2 ;;
esac
