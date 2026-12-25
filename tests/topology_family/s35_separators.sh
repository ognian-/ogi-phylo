#!/usr/bin/env bash
# S35 physical, grammar and large conditional support controls.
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
root=$(realpath -e -- "$2")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
receipts() {
    (cd -- "$1" && sha256sum --quiet -c "$tables/s35-separator-receipts.sha256")
    for f in "$tables"/s35-separator-*.tsv; do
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
    "$python" -B "$t/s35_separator_census.py" "$out" literal extra
    "${CXX:-c++}" -std=c++20 -O2 "$t/s34_separator.cpp" -lgmpxx -lgmp -o "$work/s34"
    "$python" -B "$t/s35_separator_large.py" "$out" "$root" "$work/s34"
    receipts "$out"
fi
"$python" -B "$t/s35_separator_check.py" "$dest"
