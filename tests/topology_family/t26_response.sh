#!/usr/bin/env bash
# freeze after the T26 stage-one offers. run after physical wave 3 and B26 forecast.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
if [[ $# != 4 ]]; then
    echo "usage: $0 freeze|run|check|audit RESULTS CAMPAIGN TABLES" >&2
    exit 2
fi
root=$(realpath "$2")
campaign=$(realpath "$3")
publish=$(realpath -m "$4")
out=$campaign/response
here=$(cd "$(dirname "$0")" && pwd)
py=${T26_PYTHON:-${T25_PYTHON:-python3}}
workers=${T26_WORKERS:-1}
if [[ $1 != check ]]; then "$py" -B -c 'import numpy'; fi
case "$1" in
    freeze)
        mkdir "$out"
        cp "$here/t26_response_protocol.txt" "$out/protocol.txt"
        "$py" -B "$here/t26_response_core.py" "$root" "$out"
        "$py" -B "$here/t26_response_fit.py" "$root" "$out"
        ;;
    run)
        [[ $workers == 1 || $workers == 2 ]]
        "$py" -B "$here/t26_response_replica.py" prefix "$root" "$out"
        "$py" -B "$here/t26_response_replica.py" acquire "$root" "$out" "$workers"
        "$py" -B "$here/t26_response_labels.py" "$root" "$out"
        for phase in freeze acquire evaluate; do
            "$py" -B "$here/t26_response_transfer.py" "$phase" "$root" "$out"
        done
        "$py" -B "$here/t26_response_check.py" run "$root" "$out" "$publish"
        ;;
    check|audit)
        "$py" -B "$here/t26_response_check.py" "$1" "$root" "$out" "$publish"
        ;;
    *) echo "Unknown verification mode $1" >&2; exit 2 ;;
esac
