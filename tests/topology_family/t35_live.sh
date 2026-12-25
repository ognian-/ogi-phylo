#!/usr/bin/env bash
# T35 paid local retries, permission audit, archive transfers and independent replay.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
mode=run
if [[ ${1:-} == --* ]]; then
    mode=${1#--}
    shift
fi
if [[ $# != 2 ]]; then
    echo "usage: $0 [--check|--audit|--native|--native-founders|--native-live|--founders|--acquire|--extend|--report|--publish] OUTDIR/temporal RESULTS_ROOT" >&2
    exit 2
fi
python=${PYTHON:-python3}
if [[ $mode == founders || $mode == run ]]; then
    "$python" -B "$here/t35_founders.py" "$1" "$2"
    if [[ $mode == founders ]]; then exit 0; fi
fi
if [[ $mode == acquire || $mode == run ]]; then
    "$python" -B "$here/t35_grants.py" "$1" "$2"
    if [[ $mode == acquire ]]; then exit 0; fi
fi
if [[ $mode == extend || $mode == run ]]; then
    "$python" -B "$here/t35_extension.py" "$1" "$2"
    if [[ $mode == extend ]]; then exit 0; fi
    mode=report
fi
"$python" -B "$here/t35_live.py" "$mode" "$1" "$2"
