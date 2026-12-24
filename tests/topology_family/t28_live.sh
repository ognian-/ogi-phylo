#!/usr/bin/env bash
# Full prospective run, staged acquisition, verification, or numerical replay.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mode=run
if [[ ${1:-} == --* ]]; then
    mode=${1#--}
    shift
fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check|--freeze|--continue|--audit|--native|--report|--publish] OUTDIR/live RESULTS_ROOT" >&2
    exit 2
fi
"${PYTHON:-python3}" -B "$here/t28_live.py" "$mode" "$1" "$2"
