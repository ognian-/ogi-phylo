#!/usr/bin/env bash
# Exact compressed positive-junction acquisition and audit.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
mode=generate
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] OUTDIR RESULTS_ROOT" >&2; exit 2; }
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A35-B35
python=${PYTHON:-python3}
dest=$(realpath -m -- "$1")
[[ -d $2 ]]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
receipts() {
    (cd -- "$1" && sha256sum --quiet -c "$tables/s35-positive-receipts.sha256")
    for f in "$tables"/s35-positive-*.tsv; do
        cmp -- "$f" "$1/${f##*/}"
    done
}
if [[ $mode == generate ]]; then
    mkdir -p -- "$dest"
    [[ -z $(find "$dest" -maxdepth 1 -mindepth 1 -print -quit) ]] ||
        { echo "expected an empty directory" >&2; exit 2; }
    out=$dest
else
    receipts "$dest"
    out=$work/replay
    mkdir "$out"
fi
if [[ $mode != check ]]; then
    "$python" -B "$t/s35_positive_trials.py" "$out" controls small large blocked
    receipts "$out"
fi
"$python" -B "$t/s35_positive_check.py" "$dest"
