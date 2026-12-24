#!/usr/bin/env bash
# Computational replay, or two phases around independent prospective locks.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A27-B27"
workers=${T27_WORKERS:-1}

if [[ ${1:-} == --check && ( $# == 2 || $# == 3 ) ]]; then
    out=$(realpath -e -- "$2")
    if [[ $# == 3 ]]; then
        (cd -- "$3" && sha256sum --quiet -c "$tables/t27-inputs.sha256")
    fi
    cd -- "$out"
    sha256sum --quiet -c "$tables/t27-archive.sha256" archive.sha256
    for folder in prefix-{0..9} branches-{0..9} regression; do
        (cd -- "$folder" && sha256sum --quiet -c ./*.sha256)
    done
    if [[ -f prospective.sha256 ]]; then
        cmp prospective.sha256 "$tables/t27-prospective.sha256"
        (cd .. && sha256sum --quiet -c "$out/prospective.sha256")
        while read -r sha name; do
            (cd -- "../$(dirname -- "$name")" && sha256sum --quiet -c "$(basename -- "$name")")
        done < prospective.sha256
    fi
    cd -- "$tables"
    sha256sum --quiet -c t27-tables.sha256
    cd -- "$here"
    sha256sum --quiet -c "$tables/t27-driver.sha256" "$out/t27-protocol.sha256" "$out/protocol.sha256"
    python3 -B t27_depth.py
    python3 -B -c 'from t27_neutral import tiny; tiny()'
    python3 -B t26_small.py
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    export TMPDIR="$(realpath -e -- "$3")"
    python3 -B "$here/t26_replay.py" "$2" "$3" --workers "$workers"
    python3 -B "$here/t27_replay.py" "$2" "$3"
    exit 0
fi
phase=replay
if [[ ${1:-} == --open || ${1:-} == --continue ]]; then
    phase=${1#--}
    shift
fi
if ! { [[ $phase == replay && $# == 3 ]] || [[ $phase == open && $# == 2 ]] ||
       [[ $phase == continue && $# == 5 ]]; }; then
    echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR" >&2
    echo "       $0 --open RESULTS_ROOT NEW_WORK_DIR" >&2
    echo "       $0 --continue RESULTS_ROOT WORK_DIR REPORT_DIR PACKET_LOCK RESPONSE_LOCK" >&2
    echo "       $0 --check WORK_DIR [RESULTS_ROOT] | --native TOOL WORK_DIR" >&2
    exit 2
fi
root=$(realpath -e -- "$1")
out=$(realpath -m -- "$2")
export TMPDIR="$out"
if [[ $phase != continue ]]; then
    python3 -B "$here/t27_acquire.py" open "$root" "$out" --workers "${T27_OPEN_WORKERS:-2}"
fi
if [[ $phase == open ]]; then
    exit 0
fi
publish=$(realpath -m -- "$3")
mkdir -p "$publish"
python3 -B "$here/t27_acquire.py" "$phase" "$root" "$out" "${@:4}" --workers "$workers"
python3 -B "$here/t27_search.py" "$root" "$out"
python3 -B "$here/t26_replay.py" --normalize "$root" "$out" --workers "$workers"
python3 -B "$here/t27_collect.py" "$root" "$out" "$publish"
python3 -B "$here/t27_report.py" "$out" "$publish"
python3 -B "$here/t27_neutral.py" "$root" "$out" "$publish"
python3 -B "$here/t27_depth.py"
python3 -B "$here/t26_small.py"
bash "$here/t27_seal.sh" "$out" "$publish"
