#!/usr/bin/env bash
# Full native campaign, including direct charts, language checks and joint price proofs.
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
mkdir metrics plans
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
sha256sum -- "$tool" "$challenge/witness.pb" "$validation"/{d2,d5,d6,d7,d8}/solution/witness.pb \
  "$validation/d9/solution/source.pb" > inputs.sha256

run_pair() {
  local name=$1 source=$2 produce=$3 verify=$4
  shift 4
  local log=metrics/${name//\//-}
  local opts=(--source "$source" --seconds 900 --work 100000000000)
  echo "$name"
  "$tool" "$produce" "${opts[@]}" --out "$name" "$@" > "$log.json"
  "$tool" "$verify" "${opts[@]}" --result "$name" "$@" > "$log.verify.json"
}

plan() {
  local d=$1 sol=$validation/$1/solution name=plan-$1
  local args=(--slack --repack --target)
  if [[ $d == d10 ]]; then
    sol=$challenge
    name=target-d10
    args+=(--if-better)
  fi
  args+=(--certificate "$sol/certificate")
  if [[ $d == d2 || $d == d6 ]]; then
    run_pair "plans/$name" "$sol/witness.pb" plan-topologies verify-plan "${args[@]}"
  fi
  run_pair "$name" "$sol/witness.pb" plan-topologies verify-plan "${args[@]}" --joint --residual
  if [[ $d == d2 || $d == d6 ]]; then
    cmp "$name/target.tsv" "plans/$name/target.tsv"
  elif [[ $d != d5 ]]; then
    cmp "$name/target.tsv" "$here/A4-B4/$d-target.tsv"
  fi
}

families() {
  local d sol src mask mode
  local -a args
  for d in d9 d8 d7; do
    sol=$validation/$d/solution
    src=$sol/witness.pb
    args=(--direct)
    mask=32
    if [[ $d == d9 ]]; then
      src=$sol/source.pb
      mask=7ffff
    else
      args+=(--certificate "$sol/certificate" --slack)
    fi
    run_pair "direct-$d" "$src" optimal-topologies verify-topologies "${args[@]}"
    run_pair "$d" "$src" optimal-topologies verify-topologies "${args[@]}" --factor
    run_pair "factor-$d" "$src" factor-grammar verify-factor --grammar "direct-$d/grammar.tsv"
    cmp "$d/grammar.tsv" "factor-$d/grammar.tsv"
    if [[ $d != d9 ]]; then
      args+=(--factor --repack)
      run_pair "repack-$d" "$src" optimal-topologies verify-topologies "${args[@]}"
      run_pair "joint-$d" "$src" optimal-topologies verify-topologies "${args[@]}" --joint
      for mode in joint repack; do cmp "$d/grammar.tsv" "$mode-$d/grammar.tsv"; done
    fi
    args=(--grammar "$d/grammar.tsv" --samples 64)
    run_pair "count-$d" "$src" query-grammar verify-grammar "${args[@]}" --seed 71
    run_pair "query-$d" "$src" query-grammar verify-grammar "${args[@]}" --require "$mask" --seed 101
  done
}

plan d10 & job1=$!
plan d6 & job2=$!
plan d2 & job3=$!
families & job4=$!
( for d in d5 d8 d7; do plan "$d"; done ) & job5=$!
rc=0
for job in "$job1" "$job2" "$job3" "$job4" "$job5"; do
  wait "$job" || rc=1
done
if (( rc )); then exit 1; fi
for d in d7 d8; do cmp "plan-$d/joint.tsv" "joint-$d/joint.tsv"; done
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a5-b5.sha256"
