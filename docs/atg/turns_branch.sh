#!/usr/bin/env bash
# Rebuild from the frozen pair and triple menus into a fresh directory.
set -euo pipefail
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
W=$1
R=$2
D=$3
P=docs/atg
G=$R/growth
T=$R/triples
mkdir -p "$D"
g++ -std=c++20 -O3 -fPIC -shared "$P/preserve_cover.cpp" -o "$D/fast.so"
python -uB "$P/turns_branch.py" "$W" "$D"
extend_pairs() {
  local prefix=$1 out=$2
  shift 2
  python -uB "$P/turns_branch_extend.py" "$D/$prefix" "$D/$out" "$@"
}
append_triples() {
  python -uB "$P/turns_branch_triple.py" "$D/$1" "$D/$2" "$3"
}
search_assignments() {
  local prefix=$1 seed=$2 name=$3
  shift 3
  python -uB "$P/cursors_branch_search.py" "$D" "$D/$prefix" "$D/$seed" "$name" --target 627 "$@"
}
search_assignments base seeds.points known --transfers
extend_pairs base tight "$G/tight.pool" --panels "$W/branch/transfers.points" "$D/known.points"
extend_pairs tight union "$G/known.pool" --panels "$D/known.points"
search_assignments union known.points replacements --transfers
append_triples union triad "$T/initial.json"
search_assignments triad seeds.points coarse --seconds 680 --probes 7 --rounds 2 --keep 1400
search_assignments triad coarse.point broad --transfers
extend_pairs triad pass2 "$G"/{coarse.pool,broad.pool,union.extra} --panels "$D/broad.points"
search_assignments pass2 broad.points ring --transfers
search_assignments pass2 coarse.point full2 --seconds 720 --probes 4 --rounds 2 --keep 1400 --near
extend_pairs pass2 pass3 "$G/second.extra"
search_assignments pass3 full2.point late --transfers
python -B "$P/turns_branch_unique.py" "$D/further.json" --old "$T/initial.json" --proposals "$T"/{wedges,wedges3}.json
append_triples pass3 wedge "$D/further.json"
extend_pairs wedge pass4 "$G/full.pool" --panels "$D/late.points"
extend_pairs pass4 pass5 "$G"/{third.extra,late.pool} --panels "$D/late.points"
search_assignments pass5 late.points final --transfers
python -B "$P/turns_branch_unique.py" "$D/charged.json" --old "$T/initial.json" "$D/further.json" --proposals "$T/tight.json"
append_triples pass5 pass6 "$D/charged.json"
python -B "$P/turns_branch_audit.py" "$D" pass6 "$W/branch/transfers.points" "$D"/{known,broad,late,final}.points
python -B "$P/turns_branch_test.py" "$D"
search_assignments pass6 full2.point last --seconds 720 --probes 4 --rounds 2 --keep 1400 --near
python -B "$P/turns_branch_proof.py" "$D" "$W/growth/deeperbase" "$D/pass6" "$D/last.tree" issued "$R/release/triple/bin/larch3" --goal 627
python -B "$P/turns_branch_next.py" "$D/pass6" "$D/next" "$D"/{final,late,broad,known}.points "$W/branch/transfers.points"
python -B "$P/turns_branch_verify.py" "$D"
python -B "$P/turns_branch_family.py" "$D"
