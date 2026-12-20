#!/usr/bin/env bash
# d10 paired starts. Only the sampler sees the A3 conditional clades.
# Optional independent replay and table from the repo root
# python3 -B publication/benchmark-a4-optimize.py NEW_WORK_DIR
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 || $# > 4 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [A3_TARGET_D10]]" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
panel=$archive/candidate/panels/public/cold/d10/solution
if (( $# == 4 )); then
  plan=$(realpath -e -- "$4")
  cmp -- "$plan/RESULT.json" "$here/A3-B3/d10-conditional.json"
  cmp -- "$plan/hierarchy.tsv" "$here/A3-B3/d10-conditional.tsv"
fi
mkdir -- "$2"
cd -- "$2"
mkdir plan
cp -- "$here/A3-B3/d10-conditional.json" plan/RESULT.json
cp -- "$here/A3-B3/d10-conditional.tsv" plan/hierarchy.tsv
sha256sum -- "$tool" "$panel/source.pb" "$panel/witness.pb" plan/{RESULT.json,hierarchy.tsv} > inputs.sha256

# Row 14 is the full root, outside the set of proper internal clades.
locks=()
while IFS=$'\t' read -r row mask; do
  if (( row < 14 )); then locks+=(--protect "$mask"); fi
done < plan/hierarchy.tsv
(( ${#locks[@]} == 28 ))
# These particular d10 names are alphabetic accessions and digits.
ranks() { sed -n 's/^.*"mask_order":\(\[[^]]*\]\).*$/\1/p' "$1"; }
ranks plan/RESULT.json > plan/names.json
[[ -s plan/names.json ]]

optimize() {
  local start=$1 trial=$2 rc=0
  "$tool" optimize --source "$start" --out "$trial/search" --threads 1 --seed 799403361 \
    --refine --literal-start --founder-arm single --founder-work 50000000 \
    --founder-rounds 6 --seconds 60 > "$trial/search.log" 2>&1 || rc=$?
  if [[ $rc != 0 && $rc != 3 ]] || [[ ! -s $trial/search/RESULT.json ]]; then
    cat "$trial/search.log" >&2
    exit 1
  fi
  cmp -- "$start" "$trial/search/source.pb"
  echo "$trial $(tail -1 "$trial/search.log")"
}

for tag in warm cold; do
  source=$panel/witness.pb
  if [[ $tag == cold ]]; then source=$panel/source.pb; fi
  mkdir "$tag" "$tag/original"
  optimize "$source" "$tag/original"
  for seed in 71 181 293 409 523 619 727 811; do
    mkdir "$tag/$seed"
    for mode in natural random random-locked tournament tournament-locked; do
      trial="$tag/$seed/$mode"
      mkdir "$trial"
      args=(--source "$source" --samples 1 --seed "$seed")
      if [[ $mode != natural ]]; then args+=(--release 12); fi
      if [[ $mode == random* ]]; then args+=(--random-release); fi
      if [[ $mode == *-locked ]]; then args+=("${locks[@]}"); fi
      "$tool" symbolic-topologies "${args[@]}" --out "$trial/draw" > "$trial/draw.json"
      "$tool" verify-symbolic "${args[@]}" --result "$trial/draw" > "$trial/replay.json"
      ranks "$trial/draw/RESULT.json" | cmp -- plan/names.json -
      optimize "$trial/draw/sample.pb" "$trial"
    done
  done
done
sha256sum --check --quiet inputs.sha256
