#!/usr/bin/env bash
# Native producer data plus NumPy research diagnostics. Never overwrite locks.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
here=$(cd "$(dirname "$0")" && pwd)
data=$(realpath "${2:?train|forecast|grade RESULTS_ROOT TEMPORAL_DIR MODES_DIR}")
temporal=$(realpath "${3:?missing temporal archive}")
work=${4:?missing modes output}
mkdir -p "$work"
work=$(realpath "$work")
py=${PYTHON:-python3}
case $1 in
    train|forecast)
        part=train
        if [[ $1 == forecast ]]; then part=held; fi
        test -s "$temporal/$part/lock.sha256"
        "$py" -B "$here/t20_modes_chart.py" "$data" "$temporal" "$work/$part.jsonl" "$part"
        if [[ $1 == forecast ]]; then
            "$py" -B "$here/t20_modes.py" "$temporal" "$work"
        fi
        ;;
    grade) "$py" -B "$here/t20_modes_report.py" "$temporal" "$work" ;;
    *) exit 2 ;;
esac
