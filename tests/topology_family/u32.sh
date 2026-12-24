#!/usr/bin/env bash
# Replay the registered panels, new challenge and exploratory passes separately.
set -euo pipefail
export LC_ALL=C PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
unset PYTHONOPTIMIZE
t=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$t/../../publication/A32-B32
mode=run
case ${1:-} in --check|--audit) mode=${1#--}; shift ;; esac
[[ $# == 2 ]] || { echo "usage: $0 [--check|--audit] UNIFIED_DIR RESULTS_ROOT" >&2; exit 2; }
root=$(realpath -e -- "$2")
dest=$(realpath -m -- "$1")
python=${PYTHON:-python3}
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
job=$dest
if [[ $mode != run ]]; then
    (cd "$dest" && sha256sum --quiet -c "$tables/u32-receipts.sha256")
    "$python" -B "$t/u32_report.py" "$dest" "$tmp"
    for k in results limits paired challenge deadlines time; do
        cmp "$tmp/u32-$k.tsv" "$dest/u32-$k.tsv"
    done
    if [[ $mode == audit ]]; then job=$tmp/audit; fi
fi
if [[ $mode != check ]]; then
    mkdir -- "$job"
    cp -- "$t/u32_protocol.txt" "$job/registered.txt"
    (cd "$job" && sha256sum registered.txt >protocol.sha256)
    "$python" -B "$t/u32_inputs.py" "$root" "$job"
    "${CXX:-g++}" -std=c++20 -O3 -march=native "$t/u31_centroid.cpp" -o "$job/centroid"
    "${CXX:-g++}" -std=c++20 -O3 -march=native "$t/u30_literal.cpp" -o "$job/literal"
    for group in real donor random regression; do
        extra=()
        if [[ $group == real ]]; then extra=(--literal "$job/literal"); fi
        "$python" -B "$t/u32_walk.py" "$job/$group" >"$job/$group.log"
        "$python" -B "$t/u31_oracle.py" "$job/centroid" "$job/$group" "${extra[@]}" >"$job/$group-oracle.log"
        "$python" -B "$t/u32_center.py" "$job/$group" >"$job/center-$group.log"
    done
    "$python" -B "$t/u32_check.py" "$root" "$job" "$job" >"$job/verify.log"
    mkdir -- "$job/challenge"
    (cd "$t" && sha256sum u32_walk.py u32_center.py u32_challenge.txt) >"$job/challenge/protocol.sha256"
    "$python" -B "$t/u32_challenge.py" "$job/challenge" >"$job/challenge.log"
    "$python" -B "$t/u31_oracle.py" "$job/centroid" "$job/challenge" >"$job/challenge-oracle.log"
    "$python" -B "$t/u32_rescue.py" "$job/challenge" >"$job/rescue.log"
    "$python" -B "$t/u32_report.py" "$job" "$job"
    "$python" -B "$t/u32_blocks.py" "$job/challenge" >"$job/blocks.log"
fi
for k in conditions results limits paired verification challenge; do
    cmp "$job/u32-$k.tsv" "$tables/u32-$k.tsv"
done
cmp "$job/challenge/blocks.tsv" "$tables/u32-blocks.tsv"
(cd "$job" && sha256sum --quiet -c "$tables/u32-receipts.sha256")
extra=$(dirname -- "$dest")/cross
if [[ $mode == audit ]]; then extra=$tmp/cross; fi
if [[ $mode == check ]]; then
    "$python" -B "$t/u32_cross.py" "$extra" "$job" --check "$tmp"
    cmp "$tmp/u32-cross-summary.tsv" "$extra/u32-cross-summary.tsv"
else
    "$python" -B "$t/u32_cross.py" "$extra" "$job" >"$job/cross.log"
fi
for k in cross cross-summary; do
    cmp "$extra/u32-$k.tsv" "$tables/u32-$k.tsv"
done
echo "U32 registered walks, named results, exploratory passes and U31 regressions verified"
