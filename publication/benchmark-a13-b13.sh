#!/usr/bin/env bash
# Independent continuations of verified A12 plans. Never overwrite evidence.
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [A12_RUN]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
prior=$(realpath -e -- "${4:-$here/../../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm/run}")
mkdir -- "$2"
cd -- "$2"
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a12-b12.sha256")
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

campaign() {
  local dir=$1 name=$2 cap=$3 sol=$validation/${2#plan-}/solution pin input=$prior/$2
  shift 3
  if [[ $name == target-d10 ]]; then
    sol=$challenge
    input=$prior/fixed/$name
  elif [[ $name == plan-d2 ]]; then
    input=$prior/joint/$name
  fi
  mkdir -p -- "$dir/metrics"
  pin=$(cat "$input"/{RESULT.json,disjoint.json,boxes.tsv,trials.tsv,visits.tsv,best.tsv,variants.tsv,common.tsv,schedule.tsv,local.tsv,passes.tsv,conditional.tsv,inside.tsv} | sha256sum)
  local options=(--frontier --reuse "$input" --extend "${pin%% *}" --continue-boxes
                 --work "$cap" --seconds 3600 --source "$sol/witness.pb"
                 --certificate "$sol/certificate" "$@")
  echo "Producing $dir/$name"
  "$tool" plan-topologies "${options[@]}" --out "$dir/$name" >"$dir/metrics/$name.json"
  echo "Verifying $dir/$name"
  "$tool" verify-plan "${options[@]}" --result "$dir/$name" >"$dir/metrics/$name.verify.json"
}

pairs() {
  campaign . plan-d2 64000000000 --pair-focus 6,7,14,17,18,38,41,42,64,71
}
sample() {
  local arg=(--pair-focus 38,41,42 --early-stop --probe-work 900000000)
  campaign sample plan-d2 10000000000 "${arg[@]}"
  campaign targeted plan-d2 10000000000 "${arg[@]}" --priority 433/4,1075/8,226/1
  campaign one plan-d2 10000000000 "${arg[@]}" --priority 433/4
  campaign chart plan-d2 4000000000 --split-focus 64 --chart-split
}

local_test() {
  campaign . plan-d6 8000000000 --pair-focus 3,4,6,7 --local-focus 3,4,6,7 --responses
}
all_test() {
  local ids
  ids=$(awk -F '\t' 'NR>1 && !$11 {print $1}' "$prior/plan-d6/boxes.tsv" | paste -sd, -)
  campaign all plan-d6 95000000000 --local-focus "$ids" --responses
}

balanced() {
  campaign "$1" target-d10 26000000000 --if-better --limited-focus 28,51,56,63 \
    --probe-work 500000000 --early-stop --reserve-tests 2 "${@:2}"
}
paired() {
  campaign "$1" target-d10 26000000000 --if-better --pair-focus 63 \
    --probe-work 4000000000 --early-stop "${@:2}"
}
full() {
  campaign full target-d10 80000000000 --if-better --focus 28,51,56,63 --early-stop
}
absence() {
  campaign absence target-d10 26000000000 --if-better --limited-focus 28,51,56,63 \
    --probe-work 1 --absence-prefix 256
}
chain() {
  campaign "$1" target-d10 55000000000 --if-better --split-focus 28,51,56,63 \
    --absence-prefix 32 "${@:2}"
}
broad() {
  local focus=2,18,26,28,45,47,48,49,51,53,54,56,59,63,77,78,80,81,83,84,86,91,92,94,96,97,100,102,104,105,106,107,108,110,111,112,113,114,115,118
  campaign broad target-d10 185000000000 --if-better --split-focus "$focus" \
    --absence-prefix 4 --priority "$order"
}
order=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2

controls() {
  campaign . plan-d5 1000000000 --partitioned
  campaign . plan-d7 2000000000 --partitioned --multiset
  campaign . plan-d8 1000000000 --partitioned --multiset
}
# Campaigns are sequential internally. Bound simultaneous runs on smaller hosts.
parallel=${JOBS:-15}
[[ $parallel =~ ^[1-9][0-9]*$ ]] || exit 2
jobs=()
rc=0
launch() {
  if (( ${#jobs[@]} >= parallel )); then
    wait "${jobs[0]}" || rc=1
    jobs=("${jobs[@]:1}")
  fi
  "$@" &
  jobs+=("$!")
}
launch broad
launch full
launch pairs
launch chain chain
launch chain narrow --priority "$order"
launch absence
launch paired pairs
launch paired targeted --priority 376/2,654/8
launch balanced .
launch balanced priority --priority 413/9,376/2,654/8,359/4
launch all_test
launch sample
launch controls
launch local_test
launch campaign chain plan-d2 8000000000 --split-focus 64 --absence-prefix 8
launch campaign short plan-d2 8000000000 --split-focus 64 --absence-prefix 2 --priority 1138/2,1075/8
for job in "${jobs[@]}"; do wait "$job" || rc=1; done
(( rc == 0 )) || exit 1
sha256sum --quiet -c inputs.sha256
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a12-b12.sha256")
sha256sum --quiet -c "$here/benchmark-a13-b13.sha256"
