#!/usr/bin/env bash
# Acquire new runs, independently grade sealed receipts or repeat all transactions.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
unset PYTHONOPTIMIZE
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A33-B33
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] UNIFIED_DIR RESULTS_ROOT" >&2; exit 2; }
python=${PYTHON:-python3}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$(realpath -m -- "$1")
root=$(realpath -e -- "$2")
if [[ $mode == audit ]]; then job=$tmp/unified; fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    cp "$t/u33_protocol.txt" "$job/registered.txt"
    (cd "$job" && sha256sum registered.txt >protocol.sha256)
    "$python" -B "$t/u33_inputs.py" "$root" "$job"
    "$python" -B "$t/u33_steer.py" "$job" "$job"
    "$python" -B "$t/u33_price.py" "$root" "$job" "$job" >"$job/steer-graft.log"
    sed 's/n > 11/n > 12/' "$t/u31_centroid.cpp" >"$job/centroid.cpp"
    "${CXX:-g++}" -std=c++20 -O3 -march=native "$job/centroid.cpp" -o "$job/centroid"
    (cd "$t"; "$python" -B -c 'from u31_oracle import controls; import sys; controls(*sys.argv[1:])' \
        "$job/centroid" "$root/larch3-A32-B32.KvjqtxmH/unified/literal") >"$job/controls.log"
    for group in real donor regression random; do
        "$python" -B "$t/u33_walk.py" "$job/$group" >"$job/$group.log"
        "$python" -B "$t/u31_oracle.py" "$job/centroid" "$job/$group" >"$job/oracle-$group.log"
    done
    "$python" -B "$t/u33_recover.py" "$job" real donor regression random >"$job/recover.log"
    "$python" -B "$t/u33_check.py" "$root" "$job" "$job" >"$job/check.log"
    for j in 0 1; do
        "$python" -B "$t/u33_shrink.py" "$job" "$j" >"$job/shrink$j.log"
    done
    "$python" -B "$t/u33_packing.py" "$job" "$job" >"$job/packing.log"
    "$python" -B "$t/u33_cover.py" "$job" "$job" >"$job/cover.log"
    "$python" -B "$t/u33_return.py" "$job" "$job" >"$job/return.log"
    "$python" -B "$t/u33_report.py" "$job" "$job"
else
    "$python" -B "$t/u33_report.py" "$job" "$tmp"
    "$python" -B "$t/u33_steer.py" "$job" "$tmp" >"$tmp/steer.log"
    for k in projections steering prices steer-summary verification cases limits deadlines time edits shrink; do
        cmp "$tmp/u33-$k.tsv" "$job/u33-$k.tsv"
    done
fi
cmp "$job/registered.txt" "$t/u33_protocol.txt"
(cd "$job" && sha256sum --quiet -c "$tables/u33-receipts.sha256")
for k in grafts conditions cases limits steering projections steer-summary verification edits shrink packing cover return; do
    cmp "$job/u33-$k.tsv" "$tables/u33-$k.tsv"
done
echo 'U33 receipts, chart selection and steering checked'
