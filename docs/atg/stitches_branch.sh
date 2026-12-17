#!/usr/bin/env bash
# Run from the checkout with the phase archive, writing to a fresh directory.
set -euo pipefail
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
S=$(realpath "$1")
N=$2
mkdir -p "$N"
N=$(realpath "$N")
R=$(realpath "$S/../atg-repairs.F9LZ0XcE")
D=$(realpath "$S/../atg-turns.jvVVmx1v")
W=$(realpath "$S/../atg-cursors.dIplKHsI")
O=$R/branch
P=docs/atg
B=$S/release/install/bin/larch3
function stitches_run() {
    local file=$1
    shift
    python -uB "$P/stitches_branch${file}.py" "$@"
}
test ! -f "$N/open.info"
stitches_run _test
for kind in moves box; do
    src="$P/stitches_branch_box.cpp"
    if test "$kind" = moves; then src="$P/repairs_branch_moves.cpp"; fi
    g++ -std=c++20 -O3 -march=native -fPIC -shared "$src" -o "$N/$kind.so"
done
python -uB "$P/repairs_branch_moves.py" "$D/branch" "$O/cross" "$O/last.points" "$N/moves.so" "$N/grow"
stitches_run '' "$O/cross" "$N/base" "$O/last.points" "$N/"grow*.points
stitches_run _box "$N/box.so" "$N/base" "$N/extent"
python -uB "$P/cursors_branch_search.py" "$N" "$O/cross" "$O/last.points" distant --target 628 --seconds 360 --rounds 2 --probes 4 --keep 1450
stitches_run _price "$O/cross" "$N/open" "$S/dual/quick.json" "$S/triples/first.json" "$S/growth/early.cuts"
stitches_run _near "$N/open" "$S/signal/site631.txt" "$O/priced.tree" "$N/nearest" --seconds 120
stitches_run _near "$N/open" "$R/signal/site629.txt" "$O/priced.tree" "$N/nearest629" --seconds 120
stitches_run _near "$N/open" "$S/signal/site631.txt" "$O/priced.tree" "$N/fixed" --seconds 120 --force 162 498 528
stitches_run _neighborhood "$N/open" "$R/signal/site629.txt" "$O/priced.tree" "$N/moves.so" "$N/one"
stitches_run _price "$N/open" "$N/locked" "$S/dual/locked.json" "$S/triples/hold.json"
stitches_run _price "$N/locked" "$N/lift" "$S/growth/lift.cuts"
stitches_run _price "$N/lift" "$N/still" --start 1210600 "$N"/extent*.points "$N/distant.point" "$N/one.points" "$N/fixed.point" "$N/nearest.point"
stitches_run '' "$N/lift" "$N/local" "$N/one.points"
stitches_run _box "$N/box.so" "$N/local" "$N/around"
stitches_run _leaves "$O/priced.tree" "$N/lift" "$N/reprice" "$N"/still*.points
stitches_run _issue "$N" "$W/growth/deeperbase" "$N/lift" "$N/reprice.tree" issued "$B" --goal 627
stitches_run _price "$N/lift" "$N/screen" "$S"/dual/{nearest,onebeam}.json "$S"/triples/{table,still}.json
stitches_run _grade "$N/left" "$N"/still*.points "$N/around.points" --menus "$S"/dual/{nearest,onebeam}.json "$S"/triples/{table,still}.json
stitches_run _price "$N/screen" "$N/each" "$S"/dual/each.{json,single} "$S"/triples/left.json
stitches_run _grade "$N/edge" "$N/left.points" --menus "$S"/dual/each.{json,single} "$S"/triples/left.json
stitches_run _price "$N/each" "$N/end" "$S"/dual/{two,edge}.json "$S"/triples/later.json
stitches_run _summary "$O" "$N" "$N/total" open locked lift screen each end
stitches_run _issue "$N" "$W/growth/deeperbase" "$N/end" "$N/reprice.tree" covered "$B" --goal 627 --cover "$N/total.json"
stitches_run _binding "$N"
stitches_run _search "$N" "$N/end" "$N/edge.points" fresh
stitches_run _near "$N/end" "$R/signal/site629.txt" "$O/priced.tree" "$N/final-near" --seconds 115
