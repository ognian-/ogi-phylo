#!/usr/bin/env bash
# usage: T25_PYTHON=python3 t25_response.sh check|audit|run RESULTS_ROOT CAMPAIGN
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
if [[ $# != 3 ]]; then
    echo "usage: $0 check|audit|run RESULTS_ROOT CAMPAIGN" >&2
    exit 2
fi
root=$(realpath "$2")
campaign=$(realpath -m "$3")
dest=$here/../../publication/A25-B25
out=$campaign/response
py=${T25_PYTHON:-python3}
workers=${T25_WORKERS:-1}
mode=$1
if [[ $mode == run || $mode == audit ]]; then "$py" -c 'import numpy'; fi
case "$mode" in
    run)
        [[ $workers == 1 || $workers == 2 ]]
        mkdir -p "$campaign/temporal"
        if [[ ! -e $campaign/temporal/lineages.tsv ]]; then
            cp "${T25_LINEAGES:-$root/larch3-A25-B25.utnRMJaI/temporal/lineages.tsv}" "$campaign/temporal/lineages.tsv"
        fi
        mkdir "$out"
        "$py" "$here/t25_response_acquire.py" prefix "$root" "$out"
        "$py" "$here/t25_response_acquire.py" train "$root" "$out" "$workers"
        "$py" "$here/t25_response_features.py" "$root" "$out"
        "$py" "$here/t25_response_fit.py" "$root" "$out"
        sha256sum "$out/forecast.sha256"
        "$py" "$here/t25_response_acquire.py" held "$root" "$out" "$workers"
        "$py" "$here/t25_response_report.py" "$out"
        "$py" "$here/t25_response_transfer.py" prepare "$root" "$out"
        sha256sum "$out/transfer/forecast.sha256"
        "$py" "$here/t25_response_transfer.py" held "$root" "$out" "$workers"
        "$py" "$here/t25_response_transfer.py" report "$root" "$out"
        "$py" "$here/t25_response_scale.py" "$root" "$out"
        mode=check
        ;;
    check|audit) ;;
    *) echo "Unknown verification mode $mode" >&2; exit 2 ;;
esac
"$py" "$here/t25_response_check.py" "$mode" "$root" "$out" "$dest"
