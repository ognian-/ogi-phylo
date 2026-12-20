#!/usr/bin/env bash
# Compare each recorded incumbent or cold control with independently drawn
# refinements. Every optimizer run receives the same search settings.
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
for tag in d10 d1 d3 d4 d10-cold d8-cold; do
  d=${tag%-cold}
  panel=validation
  if [[ $d == d10 ]]; then panel=public; fi
  base="$archive/candidate/panels/$panel/cold/$d/solution"
  src="$base/witness.pb"
  if [[ $tag == *-cold ]]; then src="$base/source.pb"; fi
  mkdir "$tag"
  for seed in original 71 181 293 409; do
    trial="$tag/$seed"
    source="$src"
    if [[ $seed != original ]]; then
      args=(--source "$src" --samples 1 --seed "$seed")
      "$tool" symbolic-topologies "${args[@]}" --out "$trial-draw" > "$trial-draw.json"
      "$tool" verify-symbolic "${args[@]}" --result "$trial-draw" > "$trial-replay.json"
      source="$trial-draw/sample.pb"
    fi
    rc=0
    "$tool" optimize --source "$source" --out "$trial" --threads 1 --seed 799403361 \
      --refine --literal-start --founder-arm single --founder-work 50000000 \
      --founder-rounds 2 --seconds 60 >"$trial.log" 2>&1 || rc=$?
    if [[ $rc != 0 && $rc != 3 ]] || [[ ! -s $trial/RESULT.json ]]; then
      cat "$trial.log" >&2
      exit 1
    fi
    echo "$trial $(tail -1 "$trial.log")"
  done
done
