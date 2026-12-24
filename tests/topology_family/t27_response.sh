#!/usr/bin/env bash
# Stage freeze after opening and before the independent forecast locks are consumed.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
if [[ $# != 4 ]]; then
    echo "usage: $0 freeze|run|check|audit RESULTS CAMPAIGN TABLES" >&2
    exit 2
fi
root=$(realpath "$2")
campaign=$(realpath "$3")
publish=$(realpath -m "$4")
out=$campaign/response
here=$(cd "$(dirname "$0")" && pwd)
py=${T27_PYTHON:-${T26_PYTHON:-python3}}
if [[ $1 != check ]]; then "$py" -B -c 'import numpy'; fi
case "$1" in
    freeze)
        mkdir "$out"
        "$py" -B "$here/t27_response_frame.py" "$root" "$out"
        "$py" -B "$here/t27_response_fit.py" "$root" "$out"
        ;;
    run)
        "$py" -B "$here/t27_response_extra.py" "$root" "$out"
        "$py" -B "$here/t27_response_labels.py" "$root" "$out"
        "$py" -B "$here/t27_response_check.py" run "$root" "$out" "$publish"
        ;;
    check|audit)
        "$py" -B "$here/t27_response_check.py" "$1" "$root" "$out" "$publish"
        ;;
    *) echo "Unknown verification mode $1" >&2; exit 2 ;;
esac
