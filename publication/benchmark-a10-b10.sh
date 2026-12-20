#!/usr/bin/env bash
# Intersect all pinned pair exclusions before testing additional questions.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [A9_RUN]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
prior=$(realpath -e -- "${4:-$here/../../ogi-phylo-results/larch3-A9-B9.XERP20pk/run}")
mkdir -- "$2"
cd -- "$2"
mkdir metrics
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a9-b9.sha256")
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

campaign() {
  local name=$1 sol=$validation/${1#plan-}/solution pin
  shift
  if [[ $name == target-d10 ]]; then sol=$challenge; fi
  pin=$(cat "$prior/$name"/{RESULT.json,propagation.json,rounds.tsv,deductions.tsv,cross.tsv,best.tsv,variants.tsv,common.tsv} | sha256sum)
  local options=(--frontier --reuse "$prior/$name" --extend "${pin%% *}" --disjoint
                 --work 2000000000000 --seconds 3600 --source "$sol/witness.pb"
                 --certificate "$sol/certificate" "$@")
  echo "Producing $name"
  "$tool" plan-topologies "${options[@]}" --out "$name" >"metrics/$name.json"
  echo "Verifying $name"
  "$tool" verify-plan "${options[@]}" --result "$name" >"metrics/$name.verify.json"
}

# The d10 comparison budgets each of the four additional seeds separately.
campaign target-d10 --if-better --focus 80,150,256 --limited-focus 154,158 \
  --pair-focus 84,176 --probe-work 4000000000 & a=$!
campaign plan-d6 --focus 645,696 --split-focus 313,315 & b=$!
campaign plan-d2 --pair-focus 342,538 & c=$!
campaign plan-d5 --partitioned & d=$!
campaign plan-d7 --partitioned --multiset & e=$!
campaign plan-d8 --partitioned --multiset & f=$!
rc=0
for job in "$a" "$b" "$c" "$d" "$e" "$f"; do
  wait "$job" || rc=1
done
if ((rc)); then exit 1; fi
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a9-b9.sha256")
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a10-b10.sha256"
