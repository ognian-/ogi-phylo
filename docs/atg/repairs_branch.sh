#!/usr/bin/env bash
# Run from the checkout with a sibling results archive and the ATG Python environment.
set -euo pipefail
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
D=$1
R=$2
B=$R/branch
P=docs/atg
W=$(realpath "$D/../atg-cursors.dIplKHsI")
mkdir -p "$B"
export PYTHONPATH=$P
python -B -c 'from repairs_branch import verify,Path;import sys;verify(*map(Path,sys.argv[1:]))' "$D/branch" "$B"
extend_claims() {
  local prefix=$1 out=$2
  shift 2
  python -B "$P/repairs_branch.py" "$D/branch" "$prefix" "$B/$out" "$@"
}
find_replacement() {
  local prefix=$1 seed=$2 name=$3
  shift 3
  python -B "$P/cursors_branch_search.py" "$B" "$prefix" "$seed" "$name" --target 628 --seconds 360 --keep 1450 --rounds 2 --probes 4 "$@"
}
G=$R/growth
T=$R/triples
U=$R/dual
find_replacement "$D/branch/pass6" "$D/branch/next.points" initial
extend_claims "$D/branch/pass6" pair "$G"/{initial,paid}.extra
extend_claims "$B/pair" mixed "$G/fresh.extra" "$T/tight.json" --panels "$B/initial.point"
extend_claims "$B/mixed" core "$U/drop.json" --core "$T"/{pair,base}-core.json --panels "$B/initial.point"
find_replacement "$B/core" "$B/initial.point" alt --near
pair_panel=(--panels "$B/initial.point" "$B/alt.point")
extend_claims "$B/core" second "$G/second.pool" "$T/overlap.pool" "$U/drop.pool" "${pair_panel[@]}"
extend_claims "$B/second" edit "$G/"{edit,alternate}.extra "$U/changes.json" "${pair_panel[@]}"
extend_claims "$B/edit" revisit "$G/revisit.extra" "$U/double65.json" "$T/partial.pairs" "${pair_panel[@]}"
extend_claims "$B/revisit" beam "$U/beam-2.json" "$T/mixed.pairs" --core "$T/partial.json" "${pair_panel[@]}"
extend_claims "$B/beam" cross "$G/remaining.extra" "$U/beam-3.json" --core "$T/mixed.json" "${pair_panel[@]}"
g++ -std=c++20 -O3 -march=native -fPIC -shared "$P/repairs_branch_moves.cpp" -o "$B/moves.so"
python -B "$P/repairs_branch_moves.py" "$D/branch" "$B/cross" "$B/cross.points" "$B/moves.so" "$B/moves"
python -B "$P/repairs_branch_end.py" "$D" "$R"
python -B "$P/repairs_branch_owner.py" "$R"
python -B "$P/repairs_branch_boxes.py" "$D/branch" "$B/cross" "$B/priced" --sample 32
python -B "$P/repairs_branch_proof.py" "$B" "$W/growth/deeperbase" "$B/cross" "$B/priced.tree" issued "$R/release/center/bin/larch3" --goal 627
g++ -std=c++20 -O3 -fPIC -shared "$P/active_parity.cpp" -o "$B/contact.so"
g++ -std=c++20 -O3 -march=native -fPIC -shared "$P/repairs_branch_pin.cpp" -o "$B/pin.so"
python -B "$P/repairs_branch_pin.py" "$D/branch" "$B/pair" "$W/branch/inputs.npz" "$B/contact.so" "$B/pin"
for mode in condition private
do
  opts=()
  if [[ $mode == private ]]; then opts=(--private); fi
  python -B "$P/repairs_branch_conditional.py" "$D/branch" "$B/core" "$W/branch/inputs.npz" "$B/pin.so" "$B/$mode" "${opts[@]}"
done
