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
mkdir metrics original
validation=$archive/candidate/panels/validation/cold
challenge=$archive/candidate/panels/public/cold/d10/solution
sha256sum -- "$tool" "$challenge/witness.pb" "$validation"/{d5,d7,d8}/solution/witness.pb \
  "$validation/d9/solution/source.pb" > inputs.sha256

run_pair() {
  local name=$1 source=$2 produce=$3 verify=$4
  shift 4
  local log=metrics/$(basename -- "$name")
  if [[ $name == original/* ]]; then log=$log.original; fi
  echo "$name"
  "$tool" "$produce" --source "$source" --seconds 360 --out "$name" "$@" > "$log.json"
  "$tool" "$verify" --source "$source" --seconds 360 --result "$name" "$@" > "$log.verify.json"
}

plans() {
  local d sol name
  local -a args
  for d in d10 d7 d8 d5; do
    sol=$validation/$d/solution
    name=plan-$d
    args=(--slack)
    if [[ $d == d10 ]]; then
      sol=$challenge
      name=target-d10
      args+=(--if-better)
    fi
    args+=(--certificate "$sol/certificate")
    run_pair "original/$name" "$sol/witness.pb" plan-topologies verify-plan "${args[@]}"
    run_pair "$name" "$sol/witness.pb" plan-topologies verify-plan "${args[@]}" --repack --target
  done
  cmp target-d10/hierarchy.tsv "$here/A3-B3/d10-conditional.tsv"
  cmp original/target-d10/RESULT.json "$here/A3-B3/d10-conditional.json"
}

families() {
  local d sol src mask artifact
  local -a args
  for d in d5 d7 d8 d9; do
    sol=$validation/$d/solution
    src=$sol/witness.pb
    args=(--grammar)
    case $d in
      d5)
        mask=1f90000004efb51000000200000000188864802007aea0000
        args+=(--tight-covers --multiset) ;;
      d7|d8)
        mask=32
        args+=(--bounded-chart --certificate "$sol/certificate" --slack --repack)
        run_pair "binary-$d" "$src" optimal-topologies verify-topologies "${args[@]}"
        args+=(--symbolic-replay) ;;
      d9)
        src=$sol/source.pb
        mask=7ffff
        args+=(--conditional) ;;
    esac
    run_pair "$d" "$src" optimal-topologies verify-topologies "${args[@]}"
    if [[ $d == d7 || $d == d8 ]]; then
      for artifact in grammar.json grammar.tsv dag.json topologies.pb; do
        cmp "$d/$artifact" "binary-$d/$artifact"
      done
    fi
    args=(--grammar "$d/grammar.tsv")
    run_pair "count-$d" "$src" query-grammar verify-grammar "${args[@]}" --samples 64 --seed 71
    run_pair "query-$d" "$src" query-grammar verify-grammar "${args[@]}" --require "$mask" --samples 64 --seed 101
    awk -F '\t' 'NR==1 {gsub(/,/,"\n",$2); print $2}' "query-$d/samples.tsv" > "$d.clades"
    run_pair "member-$d" "$src" query-grammar verify-grammar "${args[@]}" --contains "$d.clades"
    run_pair "empty-$d" "$src" query-grammar verify-grammar "${args[@]}" --require 3 --require 5 --samples 1
  done
}

plans & plan_job=$!
families & family_job=$!
bash "$here/benchmark-a4-optimize.sh" "$tool" search "$archive" & search_job=$!
rc=0
for job in "$plan_job" "$family_job" "$search_job"; do
  wait "$job" || rc=1
done
if (( rc )); then exit 1; fi
sha256sum --check --quiet inputs.sha256
sha256sum --check --quiet "$here/benchmark-a4-b4.sha256"
