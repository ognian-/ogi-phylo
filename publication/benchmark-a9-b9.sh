#!/usr/bin/env bash
# Propagate clade decisions to a fixed point on the pinned A7 partitions.
set -euo pipefail
export LC_ALL=C
umask 077
mode=full
if [[ ${1:-} == --matched ]]; then
  mode=matched
  shift
fi
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 [--matched] LARCH3 NEW_WORK_DIR [R21_ARCHIVE [A7_RUN]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
prior=$(realpath -e -- "${4:-$here/../../ogi-phylo-results/larch3-A7-B7.0SleUZVm/run}")
mkdir -- "$2"
cd -- "$2"
mkdir metrics
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a7-b7.sha256")
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

campaign() {
  local name=$1 focus=$2 sol=$validation/${1#plan-}/solution pin
  local options=(--frontier --reuse "$prior/$name" --work 2000000000000 --seconds 3600)
  pin=$(cat "$prior/$name"/{RESULT.json,adaptive.tsv} | sha256sum)
  options+=(--extend "${pin%% *}" --focus "$focus" --propagate)
  case "$name" in
    target-d10) sol=$challenge; options+=(--if-better) ;;
    plan-d5) options+=(--partitioned) ;;
    plan-d7|plan-d8) options+=(--partitioned --multiset) ;;
  esac
  if [[ -n ${3:-} ]]; then options+=(--pair-focus "$3"); fi
  options+=(--source "$sol/witness.pb" --certificate "$sol/certificate")
  echo "Producing $name"
  "$tool" plan-topologies "${options[@]}" --out "$name" >"metrics/$name.json"
  echo "Verifying $name"
  "$tool" verify-plan "${options[@]}" --result "$name" >"metrics/$name.verify.json"
}

d2=$(awk -F '\t' '$17=="open"{print $1}' "$prior/plan-d2/adaptive.tsv" | paste -sd, -)
d6=53,147,149,165,167,209,211,227,229,301,309,313,315
if [[ $mode == matched ]]; then
  # Hold the A8 focus lists fixed and measure singleton propagation alone.
  campaign target-d10 36,289 & a=$!
  campaign plan-d6 "$d6" & b=$!
  campaign plan-d2 "$d2" & c=$!
  jobs=("$a" "$b" "$c")
  manifest=benchmark-a9-b9-matched.sha256
else
  campaign target-d10 36,84,160,176,289 & a=$!
  campaign plan-d6 "$d6,411" 313,315,411 & b=$!
  campaign plan-d2 "$d2" 50 & c=$!
  campaign plan-d5 1,2 & d=$!
  campaign plan-d7 1,3,5,7,8,9 & e=$!
  campaign plan-d8 2,3,4 & f=$!
  jobs=("$a" "$b" "$c" "$d" "$e" "$f")
  manifest=benchmark-a9-b9.sha256
fi
rc=0
for job in "${jobs[@]}"; do
  wait "$job" || rc=1
done
if ((rc)); then exit 1; fi
(cd "$prior"; sha256sum --quiet -c "$here/benchmark-a7-b7.sha256")
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/$manifest"
