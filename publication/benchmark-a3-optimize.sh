#!/usr/bin/env bash
# Every ordering receives the same literal tree and the same total founder
# allowance, including probe selection. Shadow computes and then mutes the guide.
# Set A3_FOUNDER_WORK=5000000 for the shorter paired trials (default 50000000).
# Optional audit and table from the repo root with the same case list
# python3 -B publication/benchmark-a3-optimize.py NEW_WORK_DIR [CASE...]
set -euo pipefail
export LC_ALL=C
umask 077
if (( $# < 2 )); then
  echo "usage: $0 LARCH3 NEW_WORK_DIR [R21_ARCHIVE [CASE...]]" >&2
  exit 2
fi
work=${A3_FOUNDER_WORK-50000000}
if ! [[ $work =~ ^[1-9][0-9]{0,7}$ ]] || (( work > 50000000 )); then
  echo "A3_FOUNDER_WORK must be an integer from 1 to 50000000" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
archive=$(realpath -e -- "${3:-$here/../../ogi-phylo-results/larch3-r21.e5SIe8JE}")
mkdir -- "$2"
cd -- "$2"
cases=("${@:4}")
if (( ! ${#cases[@]} )); then cases=(d8-cold d10-cold d7-cold d10); fi
sha256sum -- "$tool" > inputs.sha256
for tag in "${cases[@]}"; do
  [[ $tag =~ ^d([1-9]|10)(-cold)?$ ]] || exit 2
  d=${tag%-cold}
  panel=validation
  if [[ $d == d10 ]]; then panel=public; fi
  base="$archive/candidate/panels/$panel/cold/$d/solution"
  source="$base/witness.pb"
  if [[ $tag == *-cold ]]; then source="$base/source.pb"; fi
  mkdir "$tag"
  sha256sum -- "$source" >> inputs.sha256
  for seed in original 71 181 293 409; do
    pair="$tag/$seed"
    mkdir "$pair"
    start="$source"
    if [[ $seed != original ]]; then
      args=(--source "$source" --samples 1 --seed "$seed")
      "$tool" symbolic-topologies "${args[@]}" --out "$pair/draw" > "$pair/draw.json"
      "$tool" verify-symbolic "${args[@]}" --result "$pair/draw" > "$pair/replay.json"
      start="$pair/draw/sample.pb"
    fi
    for mode in original shadow lexical marginal conditional; do
      flags=()
      if [[ $mode != original ]]; then flags=(--probe-guide "$mode"); fi
      trial="$pair/$mode"
      rc=0
      "$tool" optimize --source "$start" --out "$trial" --threads 1 --seed 799403361 \
        --refine --literal-start --founder-arm single --founder-work "$work" \
        --founder-rounds 2 --seconds 60 "${flags[@]}" > "$trial.log" 2>&1 || rc=$?
      if [[ $rc != 0 && $rc != 3 ]] || [[ ! -s $trial/RESULT.json ]]; then
        cat "$trial.log" >&2
        exit 1
      fi
      cmp -- "$start" "$trial/source.pb"
      echo "$trial $(tail -1 "$trial.log")"
    done
  done
done
sha256sum --check --quiet inputs.sha256
