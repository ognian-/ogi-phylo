#!/usr/bin/env bash
# Usage from the checkout root: bash docs/atg/futures_split.sh RESULTS EMPTY_OUTPUT
# Supply the archived results parent and a fresh child of the atg-futures directory.
set -euo pipefail
results=$(realpath "$1")
stitches="$results/atg-stitches.OhN7cZKH"
old="$stitches/branch"
current="$results/atg-futures.nXwQj86H"
branch="$current/branch"
base="$results/atg-cursors.dIplKHsI/growth/deeperbase"
binary="$stitches/release/final/bin/larch3"
out=$(realpath -m "$2")
test "$(dirname "$out")" = "$current"
mkdir "$out"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
run_split() {
    local suffix=$1
    shift
    python -uB "docs/atg/futures_split_$suffix.py" "$@"
}
replay_split() {
    local bank=$1 tree=$2 name=$3 cover=$4
    python -uB docs/atg/stitches_branch_issue.py "$out" "$base" "$bank" "$tree" "$name" "$binary" --goal 627 --cover "$cover"
    run_split bind "$old" "$bank" "$cover" "$tree" "$out/$name"
}

g++ -std=c++20 -shared -fPIC -march=native -O3 -ffp-contract=off -o "$out/scan.so" docs/atg/futures_split_scan.cpp
run_split test "$out/scan.so"
run_split fit "$old/reprice.tree" "$old/end" "$out/panel" --active
run_split scan "$out/scan.so" "$old/end" "$out/panel.npz" "$out/bank"
run_split fit "$out/panel.tree" "$old/end" "$out/lift" --active --pool "$out/bank.top.npy"
run_split local "$out/panel.tree" "$out/panel.npz" "$branch/flex" "$out/local"
replay_split "$branch/flex" "$out/local.tree" issued "$branch/five.json"
run_split local "$out/lift.tree" "$out/lift.npz" "$branch/four" "$out/joined" --join "$out/local.tree"
run_split carry "$old" "$branch/four" "$out/local.tree" "$out/carried.json" "$branch/plus.json"
replay_split "$branch/four" "$out/joined.tree" combined "$out/carried.json"
run_split carry "$old" "$branch/nine" "$out/local.tree" "$out/final.json" "$branch/plus.json" "$branch/later.json"
replay_split "$branch/nine" "$out/joined.tree" final "$out/final.json"
anchor="$results/atg-repairs.F9LZ0XcE/signal/site629.txt"
run_split clause "$branch/four" "$out/joined.tree" "$out/combined" "$anchor"
run_split clause "$branch/nine" "$out/joined.tree" "$out/final" "$anchor"
run_split fold "$branch/nine" "$out/joined.tree" "$out/final" "$out/folded" "$binary"
