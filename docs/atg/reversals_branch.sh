#!/usr/bin/env bash
# Full discovery and reissue from earlier checkpoints. Run from the checkout.
set -euo pipefail
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath "$1")
R="$A/atg-reversals.kWiz1OWq"
N=$(realpath -m "$2")
test "$(dirname "$N")" = "$R"
mkdir "$N"
F="$A/atg-futures.nXwQj86H"
P="$F/branch"
T="$A/atg-repairs.F9LZ0XcE/signal/site629.txt"
B="$F/release/final/bin/larch3"
D=docs/atg
driver() {
    local script="$1"
    shift
    python -Bu "$D/$script.py" "$@"
}
native_check() {
    driver reversals_branch "$B" "$N/solver.so" "$N/old.so" "$@"
}
g++ -O3 -march=native -std=c++20 -shared -fPIC "$D"/{futures_branch,repairs_branch_moves}.cpp -o "$N/old.so"
g++ -O3 -march=native -std=c++20 -shared -fPIC "$D/reversals_branch.cpp" -o "$N/solver.so"
g++ -O3 -march=native -std=c++20 -shared -fPIC "$D/reversals_branch_verify.cpp" -o "$N/forest.so"
driver reversals_branch_test
driver futures_branch_price "$P/nine" "$N/base" "$P"/{fiber,fiber2}.json
driver reversals_branch_search "$F" "$N" "$N/base" "$P/bfiber.points" fresh
native_check "$F/split/final" "$T" "$N/trial" --matrices
driver reversals_branch_grade "$T" "$N/trial.npy" "$P" "$N/base" "$N/full" "$R/growth/cases.json"
driver futures_branch_price "$N/base" "$N/more" "$R"/dual/e4.{json,single}
driver reversals_branch_issue "$N" "$F" "$A/atg-cursors.dIplKHsI/growth/deeperbase" "$N/more" "$N/full.json" "$B" issued
native_check "$N/issued" "$T" "$N/certified"
driver reversals_branch_after "$N/issued" "$N/certified.json" "$T" "$D/reversals_dual_witness.json" "$N/expand.json" "$R/growth/cords.json" "$R/growth/multi.json" "$R/growth/expand.json" --cases "$R/growth/cases.json"
driver reversals_branch_transfer "$T" "$N" "$P" "$N/base" "$N/walk"
driver reversals_branch_verify "$N/forest.so" "$T" "$N" "$P" "$R/growth/cases.json"
