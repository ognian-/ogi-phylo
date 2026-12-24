#!/usr/bin/env bash
# Generate a fresh transfer prefix and audit its first-action prices.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
if [[ $# != 3 ]]; then
    echo "usage: $0 TOOL|--check OUTDIR RESULTS_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
out=$(realpath -m -- "$2")
root=$(realpath -e -- "$3")
python=${PYTHON:-python3}
if [[ $1 != --check ]]; then
    "$python" -B "$here/t28_founders.py" "$1" "$out" "$root" --workers "${T28_WORKERS:-2}"
    "$python" -B "$here/t28_founder_report.py" "$out" "$root"
else
    "$python" -B "$here/t28_founder_report.py" --check "$out" "$root"
fi
