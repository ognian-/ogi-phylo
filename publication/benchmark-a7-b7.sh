#!/usr/bin/env bash
# Adaptive topology decomposition and conditional bounds from the original R21 inputs.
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
mkdir metrics
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

# Each job starts fresh. The d10 control changes only the number of pair tests.
campaign() {
  local name=$1 k=$2 splits=$3 sol=$validation/${1#plan-}/solution
  local options=(--frontier --pairs "$k" --adaptive "$splits" --work 2000000000000 --seconds 3600)
  case "$name" in
    *-d10) sol=$challenge; options+=(--if-better) ;;
    plan-d5) options+=(--partitioned) ;;
    plan-d7|plan-d8) options+=(--partitioned --multiset) ;;
  esac
  options+=(--source "$sol/witness.pb" --certificate "$sol/certificate")
  echo "Producing $name"
  "$tool" plan-topologies "${options[@]}" --out "$name" >"metrics/$name.json"
  echo "Verifying $name"
  "$tool" verify-plan "${options[@]}" --result "$name" >"metrics/$name.verify.json"
}

campaign target-d10 4186 128 & a=$!
campaign plan-d6 1081 1536 & b=$!
campaign plan-d2 2080 256 & c=$!
campaign control-d10 1024 128 & d=$!
campaign plan-d5 6 32 & e=$!
campaign plan-d7 190 32 & f=$!
campaign plan-d8 36 32 & g=$!
rc=0
for job in "$a" "$b" "$c" "$d" "$e" "$f" "$g"; do
  wait "$job" || rc=1
done
if ((rc)); then exit 1; fi
for file in RESULT.json binary.tsv hierarchy.tsv joint.tsv profiles.tsv; do
  cmp "target-d10/$file" "control-d10/$file"
done
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a7-b7.sha256"
