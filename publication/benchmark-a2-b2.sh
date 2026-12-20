#!/usr/bin/env bash
# Execute both native campaigns. Verification is part of every paired run.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [LARCH_DATA]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
data=$(realpath -e -- "${4:-$HOME/matsen/larch/data}")
mkdir -- "$2"
cd -- "$2"
mkdir metrics scores
sha256sum -- "$tool" > inputs.sha256

run_pair() {
  local name=$1 source=$2 produce=$3 verify=$4
  shift 4
  echo "$name"
  sha256sum -- "$source" >> inputs.sha256
  "$tool" "$produce" --source "$source" --out "$name" "$@" > "metrics/$name.json"
  "$tool" "$verify" --source "$source" --result "$name" "$@" > "metrics/$name.verify.json"
}
validation=$archive/candidate/panels/validation/cold
for d in d9 d8 d7 d5 d10; do
  panel=$validation
  if [[ $d == d10 ]]; then panel=$archive/candidate/panels/public/cold; fi
  sol=$panel/$d/solution
  "$tool" verify --solution "$sol" --verify-work 100000000000 --seconds 360 > "scores/$d.json"
  witness=$sol/witness.pb
  run_pair "plain-$d" "$witness" plan-topologies verify-plan
  if [[ $d != d10 ]]; then
    run_pair "plan-$d" "$witness" plan-topologies verify-plan --certificate "$sol/certificate"
  fi
  run_pair "refine-$d" "$witness" symbolic-topologies verify-symbolic --samples 64 --seed 71 --probes 8
  if [[ $d == d9 ]]; then
    run_pair d9 "$sol/source.pb" optimal-topologies verify-topologies --conditional
  elif [[ $d == d8 ]]; then
    run_pair d8 "$witness" optimal-topologies verify-topologies --bounded-chart --certificate "$sol/certificate"
  fi
  if [[ $d == d8 || $d == d9 ]]; then
    run_pair "count-$d" "$d/topologies.pb" count-topologies verify-count --proof --support
    mask=$(awk '$2!=total { print $1; exit }' total="$(awk 'BEGIN{n=0}$2>n{n=$2}END{print n}' "count-$d/support.tsv")" "count-$d/support.tsv")
    run_pair "query-$d" "$d/topologies.pb" query-topologies verify-query --require "$mask" --samples 16 --seed 181
    # Ask whether one symbolic draw is a member of the global family.
    awk -F '\t' 'NR==1 {gsub(/,/,"\n",$2); print $2}' "refine-$d/samples.tsv" > "$d.clades"
    run_pair "member-$d" "$d/topologies.pb" query-topologies verify-query --contains "$d.clades"
  fi
done
run_pair full "$data/testcase/full_dag.pb.gz" count-topologies verify-count --proof --support
run_pair merged "$data/larch_merged_dag.pb" count-topologies verify-count --proof --support
run_pair optimized "$data/seedtree/seedtree_optimized_MADAG.pb" count-topologies verify-count \
    --proof --support --leaf-identity node-id
# The B1 reference tables were checked against independent signed counts.
awk '$2 ~ /^(full|merged|optimized)\/support.tsv$/' "$here/benchmark-a1-b1.sha256" | sha256sum --check
sha256sum --check --quiet inputs.sha256
bash "$here/benchmark-a2-search.sh" "$tool" search "$archive"
# Compare the three successful cold d8 arms from the exploratory run with
# the prior witness. Replay verifies that the named observations agree.
run_pair union-d8 "$validation/d8/solution/witness.pb" symbolic-topologies verify-symbolic \
  --union search/d8-cold/71/witness.pb --union search/d8-cold/181/witness.pb \
  --union search/d8-cold/409/witness.pb --samples 64 --seed 71
sha256sum --check --quiet "$here/benchmark-a2-b2.sha256"
