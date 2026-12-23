#!/usr/bin/env bash
# Fresh d10 physical counterfactuals and history-dependent search.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A25-B25"
workers=${T25_WORKERS:-2}

if [[ ${1:-} == --check && $# == 2 ]]; then
    out=$(realpath -e -- "$2")
    cd -- "$out"
    sha256sum --quiet -c "$tables/t25-archive.sha256" archive.sha256
    for folder in live-{0..9}; do
        (cd -- "$folder" && sha256sum --quiet -c locks.sha256)
    done
    cd -- "$tables"
    sha256sum --quiet -c t25-tables.sha256
    cd -- "$here"
    sha256sum --quiet -c "$tables/t25-driver.sha256"
    python3 -B t25_small.py
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    args=()
    if [[ ${T25_ALL:-0} == 1 ]]; then
        args+=(--all)
    fi
    python3 -B "$here/t25_replay.py" "$2" "$3" --workers "$workers" "${args[@]}"
    exit 0
fi

if (( $# != 3 )); then
    echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR" >&2
    echo "       $0 --check WORK_DIR | --native TOOL WORK_DIR" >&2
    exit 2
fi
root=$(realpath -e -- "$1")
out=$(realpath -m -- "$2")
publish=$(realpath -m -- "$3")
mkdir "$out"
mkdir -p "$publish"
python3 -B "$here/t25_acquire.py" "$root" "$out" --workers "$workers"
python3 -B "$here/t25_install.py" "$root" "$out" --workers "$workers"
python3 -B "$here/t25_live.py" "$root" "$out" --workers "$workers"
python3 -B "$here/t25_clock.py" "$root" "$out" --workers "$workers"
python3 -B "$here/t25_report.py" "$root" "$out" "$publish" --workers "$workers"
python3 -B "$here/t25_small.py" "$root" "$out" "$publish"
bash "$here/t25_seal.sh" "$out" "$publish"
