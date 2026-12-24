#!/usr/bin/env bash
# Local conditioning and variable excess on contracted children.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
unset PYTHONOPTIMIZE
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A34-B34
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] POSITIVE_DIR RESULTS_ROOT" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$(realpath -m -- "$1")
if [[ $mode == audit ]]; then job=$tmp/positive; fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    for k in grids fixtures large; do
        "${PYTHON:-python3}" -B "$t/s34_trials.py" "$job" "$k" >"$job/$k.log"
    done
fi
for k in fixtures grids large; do
    cmp "$job/s34-$k.tsv" "$tables/s34-$k.tsv"
done
echo 'S34 positive indices and exact excess checked'
