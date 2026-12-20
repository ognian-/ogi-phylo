#!/usr/bin/env bash
# Joint proofs, conditional partitions and paired topology charts.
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
mkdir metrics seed reuse
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
sha256sum -- "$tool" "$challenge"/{witness.pb,certificate/{source.pb,proof.txt}} \
  "$validation"/{d2,d5,d6,d7,d8}/solution/{witness.pb,certificate/{source.pb,proof.txt}} > inputs.sha256

# Each job uses a private output directory and its own resource meter.
pair() {
  local name=$1 op=$2 replay=$3 log=metrics/${1//\//-}
  shift 3
  echo "$name"
  "$tool" "$op" "$@" --out "$name" >"$log.json"
  "$tool" "$replay" "$@" --result "$name" >"$log.verify.json"
}

campaign() {
  local d=$1 k=$2 sol=$validation/$1/solution name=plan-$1 file
  local options=(--frontier --work 200000000000 --seconds 1200)
  local stages=()
  if [[ $d == d10 ]]; then
    sol=$challenge
    name=target-d10
    options+=(--if-better)
  fi
  options+=(--source "$sol/witness.pb" --certificate "$sol/certificate")
  pair "seed/$name" plan-topologies verify-plan "${options[@]}"
  options+=(--reuse "seed/$name")
  pair "reuse/$name" plan-topologies verify-plan "${options[@]}"
  case "$d" in
    d5) stages+=(--partitioned) ;;
    d7|d8) stages+=(--partitioned --multiset) ;;
  esac
  pair "$name" plan-topologies verify-plan "${options[@]}" --pairs "$k" "${stages[@]}"
  for file in RESULT.json binary.tsv hierarchy.tsv joint.tsv profiles.tsv; do
    cmp "seed/$name/$file" "reuse/$name/$file"
    cmp "seed/$name/$file" "$name/$file"
  done
  if [[ $d == d7 || $d == d8 ]]; then
    pair "$d" optimal-topologies verify-topologies "${options[@]}" --direct --factor
    cmp "$d/plan.json" "$name/RESULT.json"
    cmp "$d/grammar.tsv" "$here/A5-B5/$d-grammar.tsv"
    cmp "$d/grammar.json" "$here/A5-B5/$d-grammar.json"
  elif [[ $d == d5 ]]; then
    pair multiset-d5 plan-topologies verify-plan "${options[@]}" --multiset
  fi
}

campaign d10 1024 & a=$!
campaign d2 2080 & b=$!
campaign d6 1081 & c=$!
campaign d5 6 & d=$!
campaign d7 190 & e=$!
campaign d8 36 & f=$!
rc=0
for job in "$a" "$b" "$c" "$d" "$e" "$f"; do
  wait "$job" || rc=1
done
if ((rc)); then exit 1; fi
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a6-b6.sha256"
