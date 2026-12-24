#!/usr/bin/env bash
# T33 independent founders, blind paid searches and three-step budget audit.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mode=run
if [[ ${1:-} == --* ]]; then
    mode=${1#--}
    shift
fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check|--audit|--native|--native-founders|--native-live|--founders|--acquire|--report|--publish] OUTDIR/temporal RESULTS_ROOT" >&2
    exit 2
fi
if [[ $mode == founders || $mode == run ]]; then
    "${PYTHON:-python3}" -B "$here/t33_founders.py" "$1" "$2"
    if [[ $mode == founders ]]; then
        exit 0
    fi
    "${PYTHON:-python3}" -B "$here/t33_live.py" acquire "$1" "$2"
    mode=report
fi
"${PYTHON:-python3}" -B "$here/t33_live.py" "$mode" "$1" "$2"
