#!/usr/bin/env bash
# Full computational replay or separate acquisition and prospective continuation.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables="$here/../../publication/A26-B26"
workers=${T26_WORKERS:-2}

if [[ ${1:-} == --check && $# == 2 ]]; then
    out=$(realpath -e -- "$2")
    cd -- "$out"
    sha256sum --quiet -c "$tables/t26-archive.sha256" archive.sha256
    for folder in prefix-{0..9} branches-{0..9}; do
        (cd -- "$folder" && sha256sum --quiet -c ./*.sha256)
    done
    if [[ -f prospective.sha256 ]]; then
        cmp prospective.sha256 "$tables/t26-prospective.sha256"
        (cd .. && sha256sum --quiet -c "$out/prospective.sha256")
    fi
    cd -- "$tables"
    sha256sum --quiet -c t26-tables.sha256
    cd -- "$here"
    sha256sum --quiet -c "$tables/t26-driver.sha256" "$out/protocol.sha256"
    python3 -B t26_small.py
    exit 0
fi
if [[ ${1:-} == --native && $# == 3 ]]; then
    export TMPDIR="$(realpath -e -- "$3")"
    python3 -B "$here/t26_replay.py" "$2" "$3" --workers "$workers"
    python3 -B "$here/t26_mix.py" --native "$2" "$3"
    exit 0
fi

part=replay
if [[ ${1:-} == --open || ${1:-} == --continue ]]; then
    part=$1
    shift
fi
if ! { [[ $part == replay && $# == 3 ]] || [[ $part == --open && $# == 2 ]] ||
       [[ $part == --continue && $# == 5 ]]; }; then
    echo "usage: $0 RESULTS_ROOT NEW_WORK_DIR REPORT_DIR" >&2
    echo "       $0 --open RESULTS_ROOT NEW_WORK_DIR" >&2
    echo "       $0 --continue RESULTS_ROOT WORK_DIR REPORT_DIR PACKET_LOCK RESPONSE_LOCK" >&2
    echo "       $0 --check WORK_DIR | --native TOOL WORK_DIR" >&2
    exit 2
fi
root=$(realpath -e -- "$1")
out=$(realpath -m -- "$2")
export TMPDIR="$out"
if [[ $part != --continue ]]; then
    mkdir "$out"
    python3 -B "$here/t26_acquire.py" "$root" "$out" --workers "$workers"
    python3 -B "$here/t26_live.py" "$root" "$out" --workers "$workers"
fi
if [[ $part == --open ]]; then
    exit 0
fi
publish=$(realpath -m -- "$3")
mkdir -p "$publish"
locks=()
if [[ $part == --continue ]]; then
    locks=(--locks "$4" "$5")
fi
python3 -B "$here/t26_continue.py" "$root" "$out" --workers "$workers" "${locks[@]}"
python3 -B "$here/t26_branches.py" "$root" "$out" --workers "$workers"
python3 -B "$here/t26_mix.py" "$root" "$out" --workers "$workers"
python3 -B "$here/t26_replay.py" --normalize "$root" "$out" --workers "$workers"
python3 -B "$here/t26_collect.py" "$root" "$out" "$publish" --workers "$workers"
python3 -B "$here/t26_report.py" "$out" "$publish"
python3 -B "$here/t26_small.py"
bash "$here/t26_seal.sh" "$out" "$publish"
