#!/usr/bin/env bash
# Native A16 expansion controls. Only benchmark collection uses Python.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 TOOL NEW_DIR [RESULTS_ROOT]" >&2
  exit 2
fi
tool=$(realpath -e "$1")
out=$(realpath -m "$2")
root=$(realpath -e "${3:-../ogi-phylo-results}")
base="$root/larch3-A15-B15.PsYgo0iE/founder"
here=$(dirname "$(realpath -e "$0")")
mkdir "$out"
sha256sum "$tool" > "$out/tool.sha256"
grep '  starts.tsv$' "$here/../../publication/A15-B15/d10-founder.sha256" |
  (cd "$base" && sha256sum --check)
awk -F '\t' -v root="$base" 'NR>1 {print root"/starts/"$2".pb"}' "$base/starts.tsv" > "$out/all.list"
awk -F '\t' -v root="$base" 'NR>1 && $4=="anchor" {print root"/starts/"$2".pb"}' "$base/starts.tsv" > "$out/seven.list"
read -r first < "$out/all.list"
function expansion_trial {
  local name=$1 panel=$2
  shift 2
  local options=(--source "$first" --founders "$out/$panel.list" --seconds 600 "$@")
  "$tool" symbolic-topologies "${options[@]}" --out "$out/$name" > "$out/$name-produce.json"
  "$tool" verify-symbolic "${options[@]}" --result "$out/$name" > "$out/$name-verify.json"
}
expansion_trial seven seven --second 256
expansion_trial all all
expansion_trial iterated all --iterations 2
function expansion_stop {
  local status=0 name=$1
  shift
  "$tool" symbolic-topologies --source "$first" --founders "$out/seven.list" --out "$out/limited" \
    "$@" > "$out/stop-$name.log" 2>&1 || status=$?
  [[ $status == 3 && ! -e "$out/limited" ]]
}
expansion_stop memory --memory-mib 1
expansion_stop work --work 200
expansion_stop limbs --max-limbs 1
python3 -B "$here/a16_expand.py" "$out"
(
  cd "$out"
  sha256sum {seven,all,iterated}/* > manifest.sha256
)
