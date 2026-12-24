#!/usr/bin/env bash
# Build the standalone native insertion operation and audit both indices.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1
unset PYTHONOPTIMIZE
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A32-B32
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] INSERTION_DIR RESULTS_ROOT" >&2; exit 2; }
old=$(realpath -e -- "$2/larch3-A31-B31.hrSfmI5A/repair")
job=$(realpath -m -- "$1")
python=${PYTHON:-python3}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [[ $mode != run ]]; then
    (cd "$job" && sha256sum --quiet -c "$tables/s32-insertion-receipts.sha256")
    if [[ $mode == audit ]]; then job=$tmp/audit; fi
fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    "${CXX:-g++}" -Wall -Wextra -Werror -pedantic -std=c++20 -O3 "$t/s32_insert.cpp" -o "$job/insert"
    "$python" -B "$t/s32_insert.py" "$job/insert" "$job" "$old"
    "$python" -B "$t/s32_core_check.py" "$job" "$old"
    "$python" -B "$t/s32_intersect_check.py" "$job"
fi
for k in insert-small insert-scale insert-boundary core-small cores sections grids products triples; do
    cmp "$job/s32-$k.tsv" "$tables/s32-$k.tsv"
done
(cd "$job" && sha256sum --quiet -c "$tables/s32-insertion-receipts.sha256")
echo "S32 insertion, skeletons, conditioned ranks and signed intersections verified"
