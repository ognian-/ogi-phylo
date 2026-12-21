#!/usr/bin/env bash
# Continue the verified A10 partition. Never combine overlapping policies.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [A10_RUN]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
prior=$(realpath -e -- "${4:-$here/../../ogi-phylo-results/larch3-A10-B10.feAaM59Z/run}")
mkdir -- "$2"
cd -- "$2"
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a10-b10.sha256")
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

campaign() {
  local dir=$1 name=$2 cap=$3 sol=$validation/${2#plan-}/solution pin
  shift 3
  if [[ $name == target-d10 ]]; then sol=$challenge; fi
  mkdir -p -- "$dir/metrics"
  pin=$(cat "$prior/$name"/{RESULT.json,disjoint.json,boxes.tsv,trials.tsv,visits.tsv,best.tsv,variants.tsv,common.tsv} | sha256sum)
  local options=(--frontier --reuse "$prior/$name" --extend "${pin%% *}" --resume-boxes
                 --work "$cap" --seconds 3600 --source "$sol/witness.pb"
                 --certificate "$sol/certificate" "$@")
  echo "Producing $dir/$name"
  "$tool" plan-topologies "${options[@]}" --out "$dir/$name" >"$dir/metrics/$name.json"
  echo "Verifying $dir/$name"
  "$tool" verify-plan "${options[@]}" --result "$dir/$name" >"$dir/metrics/$name.verify.json"
}

# Vary the question order and the stopping policy independently. Keep
# the same per-box credits, target list and total ceiling in each panel.
comparison() {
  local dir=$1
  shift
  local two=() ten=()
  if [[ $dir == . || $dir == priority ]]; then
    two=(--priority 496/4,265/2)
    ten=(--priority 525/2)
  fi
  campaign "$dir" target-d10 20000000000 --if-better --limited-focus 85,91,92,93,96 \
    --probe-work 1600000000 "${ten[@]}" "$@"
  campaign "$dir" plan-d2 8000000000 --pair-focus 55,70 --probe-work 3000000000 "${two[@]}" "$@"
}
others() {
  campaign . plan-d5 1000000000 --partitioned
  campaign . plan-d7 2000000000 --partitioned --multiset
  campaign . plan-d8 1000000000 --partitioned --multiset
  campaign . plan-d6 6000000000 --focus 4,5,8,9,12 --early-stop --local-focus 4,5,8,9,12
  campaign split plan-d6 6000000000 --split-focus 4,5,8,9 --focus 12 --early-stop
  campaign full plan-d2 15000000000 --pair-focus 55,70 --early-stop
  campaign early target-d10 20000000000 --if-better --limited-focus 85,91,92,93,96 \
    --probe-work 1600000000 --priority 525/2 --early-stop
}
comparison . --early-stop --recycle & a=$!
comparison balanced --early-stop --recycle & b=$!
comparison fixed & c=$!
comparison priority & d=$!
others & e=$!
campaign chart target-d10 20000000000 --if-better --pair-focus 60 --probe-work 4000000000 --early-stop & f=$!
rc=0
for job in "$a" "$b" "$c" "$d" "$e" "$f"; do
  wait "$job" || rc=1
done
if ((rc)); then exit 1; fi
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a10-b10.sha256")
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a11-b11.sha256"
