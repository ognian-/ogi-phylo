#!/usr/bin/env bash
# Full native campaign, including paired receipt replay and optimizer trials.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
mkdir -- "$2"
cd -- "$2"
mkdir baseline
cd baseline
mkdir metrics
sha256sum -- "$tool" > inputs.sha256

run_pair() {
  local name=$1 source=$2 produce=$3 verify=$4
  shift 4
  echo "$name"
  sha256sum -- "$source" >> inputs.sha256
  "$tool" "$produce" --source "$source" --seconds 240 --out "$name" "$@" > "metrics/$name.json"
  "$tool" "$verify" --source "$source" --seconds 240 --result "$name" "$@" > "metrics/$name.verify.json"
}
validation=$archive/candidate/panels/validation/cold
for d in d5 d7 d8; do
  sol=$validation/$d/solution
  src=$sol/witness.pb
  cert=(--certificate "$sol/certificate" --slack)
  run_pair "plan-$d" "$src" plan-topologies verify-plan "${cert[@]}"
  if [[ $d == d5 ]]; then
    # Certify the score from the conflict graph again, independently of R21.
    run_pair d5 "$src" optimal-topologies verify-topologies --tight-covers --multiset --samples 64 --seed 71
    run_pair d5-star "$src" optimal-topologies verify-topologies --tight-covers
    # A clade present only in the second hierarchy, plus a crossing pair.
    run_pair query-d5 "$src" optimal-topologies verify-topologies --tight-covers \
      --require 1f90000004efb51000000200000000188864802007aea0000 --samples 8 --seed 101
    run_pair empty-d5 "$src" optimal-topologies verify-topologies --tight-covers --require 3 --require 5
    awk -F '\t' 'NR==1 {gsub(/,/,"\n",$2); print $2}' d5/samples.tsv > d5.clades
    run_pair member-d5 "$src" optimal-topologies verify-topologies --tight-covers --contains d5.clades
    continue
  fi
  run_pair "$d" "$src" optimal-topologies verify-topologies --bounded-chart "${cert[@]}"
  run_pair "count-$d" "$d/topologies.pb" count-topologies verify-count --proof --support
  run_pair "query-$d" "$d/topologies.pb" query-topologies verify-query --require 32 --samples 64 --seed 71
  # Intersect the complete family with the earlier certified witness.
  run_pair "witness-$d" "$src" symbolic-topologies verify-symbolic
  IFS=, read -ra clades < <(cut -f2 "witness-$d/hierarchy.tsv")
  filters=()
  for mask in "${clades[@]}"; do filters+=(--require "$mask"); done
  run_pair "bridge-$d" "$d/topologies.pb" query-topologies verify-query "${filters[@]}"
done
cmp -- count-d8/support.tsv "$here/A2-B2/d8-support.tsv"
d10=$archive/candidate/panels/public/cold/d10/solution
run_pair target-d10 "$d10/witness.pb" plan-topologies verify-plan --certificate "$d10/certificate" \
  --slack --if-better
sha256sum --check --quiet inputs.sha256
cd ..
bash "$here/benchmark-a3-certify.sh" "$tool" certify "$archive"
A3_FOUNDER_WORK=50000000 bash "$here/benchmark-a3-optimize.sh" "$tool" search "$archive"
A3_FOUNDER_WORK=5000000 bash "$here/benchmark-a3-optimize.sh" "$tool" short "$archive" d8-cold d10-cold
sha256sum --check --quiet "$here/benchmark-a3-b3.sha256"
