#!/usr/bin/env bash
# Produce fresh block diagnostics and compare exact A13 control counts.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL NEW_OUTPUT_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
mkdir -- "$out"
one() {
  local data=$1 label=$2
  shift 2
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" "$data" "$step" "$out/$label" "$@" > "$out/$label-$step.json"
  done
}
one d2 d2 --blocks --local-focus 107 --priority 313/1,433/4
for d in d5 d7 d8; do
  one "$d" "$d" --blocks
  one "$d" "control-$d" --partitioned
done
"$here/a14_blocks_replay.sh" "$tool" "$out/d2"
