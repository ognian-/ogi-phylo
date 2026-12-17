#!/usr/bin/env bash
# Run in a new directory, leaving each original study unchanged.
set -euo pipefail
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
F=$(realpath "$1")
mkdir -p "$2"
N=$(realpath "$2")
A=$(dirname "$F")
P=docs/atg
W=$A/atg-cursors.dIplKHsI
D=$A/atg-turns.jvVVmx1v
R=$A/atg-repairs.F9LZ0XcE
S=$A/atg-stitches.OhN7cZKH
O=$S/branch
B=$S/release/final/bin/larch3
T=$R/signal/site629.txt
G=$F/growth
U=$F/dual
function run_futures_branch() {
  local section=$1
  shift
  python -uB "$P/futures_branch${section}.py" "$@"
}
test ! -f "$N/d2.json"
g++ -std=c++20 -O3 -march=native -shared -fPIC "$P/futures_branch.cpp" "$P/repairs_branch_moves.cpp" -o "$N/native.so"
run_futures_branch _test
run_futures_branch '' "$N/native.so" "$O/end" "$T" "$N/d2"
run_futures_branch '' "$N/native.so" "$O/end" "$T" "$N/d3" --degree 3
python -B "$P/stitches_branch_price.py" "$O/end" "$N/first" "$U/first.json" "$U/first.single"
run_futures_branch _price "$N/first" "$N/stage" "$U/stage.json" "$G/first.cuts"
run_futures_branch _price "$N/stage" "$N/root" "$G/root.cuts"
run_futures_branch _roster "$O" "$N" "$N/third" first stage root
run_futures_branch _price "$N/root" "$N/margins" "$G/firstlp.cuts"
run_futures_branch _search "$O" "$N" "$N/margins" "$N/third.points" hot --seconds 195
run_futures_branch _price "$N/margins" "$N/flex" "$U"/{flex,seed3}.{json,single} "$G/int.cuts"
run_futures_branch _roster "$O" "$N" "$N/five" first stage root margins flex
run_futures_branch '' "$N/native.so" "$N/flex" "$T" "$N/d4" --degree 4
run_futures_branch _price "$N/flex" "$N/more" "$U"/d3.{json,single}
run_futures_branch _reduce "$N/native.so" "$N/more" "$T" "$F/split/local.tree" "$N/five.json" "$N/extra"
run_futures_branch _price "$N/more" "$N/high" "$U"/d4.{json,single} "$U/high.json"
run_futures_branch _price "$N/high" "$N/four" "$G/four.cuts"
run_futures_branch _roster "$O" "$N" "$N/join" first stage root margins flex more high four --extended --extend "$N/extra.json"
run_futures_branch _reduce "$N/native.so" "$N/four" "$T" "$F/split/local.tree" "$N/join.json" "$N/plus" --degree 3
run_futures_branch _price "$N/four" "$N/square" "$U/square3.json"
run_futures_branch _roster "$O" "$N" "$N/small" first stage root margins flex more high four square --extended --extend "$N/plus.json"
run_futures_branch _price "$N/square" "$N/nine" "$U/more.json"
run_futures_branch _roster "$O" "$N" "$N/later" first stage root margins flex more high four square nine --extended --extend "$N/small.json"
function run_futures_fiber() {
  local label=$1
  shift
  python -B "$P/stitches_triple_table.py" "$R/triples/pair" "$R/triples/pair.bin" "$S/triples/table.so" "$N/$label.json" "$@"
}
run_futures_fiber fiber "$N/later.points" --count 9 --arms 12 --limit 80 --budget 2000000 --seed 849233
python -B "$P/stitches_branch_grade.py" "$N/afiber" "$N/later.points" --menus "$N/fiber.json"
run_futures_fiber fiber2 "$N/afiber.points" --count 7 --arms 36 --limit 120 --budget 14000000 --seed 5127
python -B "$P/stitches_branch_grade.py" "$N/bfiber" "$N/afiber.points" --menus "$N/fiber2.json"
run_futures_fiber fiber3 "$N/bfiber.points" --count 3 --arms 72 --limit 40 --budget 42000000 --seed 122671
for part in '' 2; do
  python -B "$P/stitches_triple_receipt.py" "$D/triples/pass3" "$B" "$N/fiber$part.json" "$N/fiberproof$part"
done
run_futures_branch _native "$N/native.so" "$F/split/final" "$T" "$N/final" --binary "$B" --triples
run_futures_branch _join "$N" "$F/split/final" "$N/grade" "$N/fiberproof" "$N/fiberproof2"
run_futures_branch _transfer "$N" "$W" "$N/transfer.json" "$N"/{fiber,fiber2}.json "$S"/triples/{first,hold,still,table}.json
run_futures_branch _transfer "$N" "$W" "$N/many.json" "$N"/{fiber,fiber2}.json "$S"/triples/{first,hold,still,table}.json --broad
