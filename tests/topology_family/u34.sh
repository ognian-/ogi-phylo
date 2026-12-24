#!/usr/bin/env bash
# Acquire new runs, independently grade sealed receipts or repeat all transactions.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 OMP_NUM_THREADS=1
unset PYTHONOPTIMIZE U34_CATALOG U34_ROWS
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A34-B34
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
    cp "$t/u34_protocol.txt" "$job/registered.txt"
    (cd "$job" && sha256sum registered.txt >protocol.sha256)
    "$python" -B "$t/u34_inputs.py" "$root" "$job"
    "$python" -B "$t/u34_steer.py" "$job" "$job"
    (cd "$job" && sha256sum u34-prices.tsv u34-steering.tsv u34-projections.tsv >queues.sha256)
    "$python" -B "$t/u34_price.py" "$root" "$job" "$job" >"$job/steer-graft.log"
    sed 's/n > 11/n > 12/' "$t/u31_centroid.cpp" >"$job/centroid.cpp"
    "${CXX:-g++}" -std=c++20 -O3 -march=native "$job/centroid.cpp" -o "$job/centroid"
    (cd "$t"; "$python" -B -c 'from u31_oracle import controls; import sys; controls(*sys.argv[1:])' \
        "$job/centroid" "$root/larch3-A32-B32.KvjqtxmH/unified/literal") >"$job/controls.log"
    build=("${CXX:-g++}" -std=c++20 -O3 -march=native "$t/u34_native.cpp")
    "${build[@]}" -o "$job/native"
    "${build[@]}" -DU34_PROJECT -o "$job/extended"
    ln "$job/extended" "$job/project"
    ln "$job/extended" "$job/cached"
    "$job/extended" --catalogue "$job/prices.bin" >"$job/catalogue.log" 2>"$job/catalogue.bill"
    (cd "$job" && sha256sum prices.bin >prices.sha256)
    "$python" -B "$t/u34_controls.py" "$job" >"$job/native-controls.log"
    for group in real donor regression random; do
        "$python" -B "$t/u34_walk.py" "$job/$group" >"$job/walk-$group.log"
        "$python" -B "$t/u31_oracle.py" "$job/centroid" "$job/$group" >"$job/oracle-$group.log"
        "$python" -B "$t/u34_retry.py" "$job" "$group" >"$job/retry-$group.log"
    done
    "$python" -B "$t/u34_check.py" "$root" "$job" "$job" >"$job/check.log"
    "$python" -B "$t/u34_shrink.py" "$job" >"$job/shrink.log"
    "$python" -B "$t/u34_shrink.py" "$job" --certify
    "$python" -B "$t/u34_report.py" "$job" "$job"
    "$python" -B "$t/u34_project.py" "$job" >"$job/project.log"
    "$python" -B "$t/u34_cached.py" "$job" >"$job/cached.log"
    "$python" -B "$t/u34_nine.py" "$job" >"$job/nine.log"
    "$python" -B "$t/u34_follow.py" "$job" >"$job/follow.log"
    "$python" -B "$t/u34_restart.py" "$job" >"$job/restart.log"
    "$python" -B "$t/u34_restart.py" "$job" --verify
    "$python" -B "$t/u34_validate.py" "$job" "$job" --deep >"$job/validate.log"
else
    "$python" -B "$t/u34_report.py" "$job" "$tmp"
    "$python" -B "$t/u34_steer.py" "$job" "$tmp" >"$tmp/steer.log"
    "$python" -B "$t/u34_validate.py" "$job" "$tmp" >"$tmp/validate.log"
    for k in projections steering prices steer-summary verification cases limits deadlines time edits \
             shrink native-time scalar retry diagnostics build build-time; do
        cmp "$tmp/u34-$k.tsv" "$job/u34-$k.tsv"
    done
fi
cmp "$job/registered.txt" "$t/u34_protocol.txt"
(cd "$job" && sha256sum --quiet -c "$tables/u34-receipts.sha256" prices.sha256 queues.sha256)
for k in grafts conditions cases limits steering projections steer-summary verification edits shrink \
         survivors scalar retry catalogue controls exterior cached nine nine-floors follow diagnostics build restart long; do
    cmp "$job/u34-$k.tsv" "$tables/u34-$k.tsv"
done
echo 'U34 receipts, selector, diagnostics and steering checked'
