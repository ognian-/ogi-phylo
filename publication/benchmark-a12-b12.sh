#!/usr/bin/env bash
# Each variant is a separate continuation of the same verified A11 panel.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [A11_RUN]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
prior=$(realpath -e -- "${4:-$here/../../ogi-phylo-results/larch3-A11-B11.l6c0Ga7D/run}")
mkdir -- "$2"
cd -- "$2"
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a11-b11.sha256")
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

campaign() {
  local dir=$1 name=$2 cap=$3 sol=$validation/${2#plan-}/solution pin input=$prior/$2
  shift 3
  if [[ $name == target-d10 ]]; then
    sol=$challenge
    input=$prior/early/$name
  elif [[ $name == plan-d2 ]]; then
    input=$prior/full/$name
  fi
  mkdir -p -- "$dir/metrics"
  pin=$(cat "$input"/{RESULT.json,disjoint.json,boxes.tsv,trials.tsv,visits.tsv,best.tsv,variants.tsv,common.tsv,schedule.tsv,local.tsv} | sha256sum)
  local options=(--frontier --reuse "$input" --extend "${pin%% *}" --continue-boxes
                 --work "$cap" --seconds 3600 --source "$sol/witness.pb"
                 --certificate "$sol/certificate" "$@")
  echo "Producing $dir/$name"
  "$tool" plan-topologies "${options[@]}" --out "$dir/$name" >"$dir/metrics/$name.json"
  echo "Verifying $dir/$name"
  "$tool" verify-plan "${options[@]}" --result "$dir/$name" >"$dir/metrics/$name.verify.json"
}

sweep() {
  local policy=$1
  shift
  campaign "$policy" target-d10 26000000000 --if-better --limited-focus 46,49,50,52,54 \
    --probe-work 1800000000 --early-stop "$@"
}
pairs() {
  campaign . plan-d2 25000000000 --pair-focus 13,27,28,31
  campaign sample plan-d2 25000000000 --pair-focus 13,27,28,31 --probe-work 500000000
  campaign support plan-d2 25000000000 --pair-focus 1,2,11,12 --early-stop
}
controls() {
  campaign . plan-d5 1000000000 --partitioned
  campaign . plan-d7 2000000000 --partitioned --multiset
  campaign . plan-d8 1000000000 --partitioned --multiset
  campaign . plan-d6 8000000000 --pair-focus 3,4,6,7 --local-focus 3,4,6,7
}
splits() {
  campaign split target-d10 26000000000 --if-better --split-focus 58
  campaign chart target-d10 26000000000 --if-better --split-focus 58 --chart-split
}
jobs=()
sweep . --reserve-tests 2 --priority 525/2,319/2 & jobs+=("$!")
sweep first --reserve-tests 2 --priority 525/2 & jobs+=("$!")
sweep second --reserve-tests 2 --priority 319/2 & jobs+=("$!")
sweep balanced --reserve-tests 2 & jobs+=("$!")
sweep fixed --priority 525/2,319/2 & jobs+=("$!")
pairs & jobs+=("$!")
campaign joint plan-d2 33000000000 --pair-focus 1,2,11,12,13,27,28,31 --early-stop & jobs+=("$!")
controls & jobs+=("$!")
splits & jobs+=("$!")
rc=0
for job in "${jobs[@]}"; do wait "$job" || rc=1; done
if ((rc)); then exit 1; fi
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a11-b11.sha256")
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a12-b12.sha256"
