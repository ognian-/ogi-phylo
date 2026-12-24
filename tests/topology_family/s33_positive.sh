#!/usr/bin/env bash
# Positive intersection, exact excess and the S32 obstruction register.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
unset PYTHONOPTIMIZE
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A33-B33
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] POSITIVE_DIR RESULTS_ROOT" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$(realpath -m -- "$1")
if [[ $mode == audit ]]; then job=$tmp/positive; fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    "${PYTHON:-python3}" -B "$t/s33_audit.py" "$job" >"$job/audit.log"
fi
for k in fixtures grids triples; do
    cmp "$job/s33-$k.tsv" "$tables/s33-$k.tsv"
done
echo 'S33 positive indices and exact excess checked'
