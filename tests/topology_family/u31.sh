#!/usr/bin/env bash
# Frozen U31 allocation. Deterministic receipts and local timings stay separate.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A31-B31
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] UNIFIED_DIR RESULTS_ROOT" >&2; exit 2; }
root=$(realpath -e -- "$2")
dest=$(realpath -m -- "$1")
src=$(realpath -e -- "$dest/../synthetic")
python=${PYTHON:-python3}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$dest
if [[ $mode != run ]]; then
    (cd "$dest" && sha256sum --quiet -c "$tables/u31-receipts.sha256")
    "$python" -B "$t/u31_report.py" "$dest" "$tmp"
    for k in results limits paired returns deadlines time; do
        cmp "$tmp/u31-$k.tsv" "$dest/u31-$k.tsv"
    done
    if [[ $mode == audit ]]; then job=$tmp/audit; fi
fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    cp -- "$t/u31_protocol.txt" "$job/registered.txt"
    (cd "$job" && sha256sum registered.txt >protocol.sha256)
    for k in centroid literal; do
        source=$t/u31_centroid.cpp
        if [[ $k == literal ]]; then source=$t/u30_literal.cpp; fi
        "${CXX:-g++}" -std=c++20 -O3 -march=native "$source" -o "$job/$k"
    done
    for group in real synth; do
        opts=()
        extra=()
        if [[ $group == synth ]]; then
            opts=(--synthetic "$src/s31-census-walk.tsv")
        else
            extra=(--literal "$job/literal")
        fi
        "$python" -B "$t/u31_windows.py" "$job/$group" "$root" "${opts[@]}"
        "$python" -B "$t/u31_walk.py" "$job/$group" >"$job/$group.log"
        "$python" -B "$t/u31_oracle.py" "$job/centroid" "$job/$group" "${extra[@]}" >"$job/$group-oracle.log"
        "$python" -B "$t/u31_recover.py" "$job/$group"
    done
    "$python" -B "$t/u30_joint.py" "$job/regression" "$root" >"$job/regression.log"
    "$python" -B "$t/u31_pressure.py" "$root" "$job"
    "$python" -B "$t/u31_check.py" "$job" "$root" "$src" "$job" >"$job/check.log"
    "$python" -B "$t/u31_report.py" "$job" "$job"
    "$python" -B "$t/u31_spr.py" "$job" "$job" >"$job/regraft.log"
    "$python" -B "$t/u31_shrink.py" "$job" "$job" >"$job/shrink.log"
fi
for k in dag u30-joint; do
    cmp "$root/larch3-A30-B30.H0IyfLus/unified/joint/$k.tsv" "$job/regression/$k.tsv"
done
for k in results limits paired returns verification pressure neighbors feedback regraft shrink edits; do
    cmp "$job/u31-$k.tsv" "$tables/u31-$k.tsv"
done
(cd "$job" && sha256sum --quiet -c "$tables/u31-receipts.sha256")
echo "U31 deterministic receipts, named results and U30 regressions verified"
