#!/usr/bin/env bash
# Produce, then verify the fixed receipts, native eight-box request and all boxes.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL NEW_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
pub=$here/../../publication
priority=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
mkdir -- "$out"
mkdir -- "$out/metrics"
one() {
  local name=$1 request=$2
  for step in produce verify; do
    "$here/a14_case.sh" "$tool" d10 "$step" "$out/$name" --transfer "$request" \
      --priority "$priority" > "$out/metrics/$name.$step.json"
  done
}
one replay "$pub/strassen/d10-transfer.tsv" &
replay=$!
one menu "$pub/A14-B14/d10-transfer-menu.tsv" &
menu=$!
one all "$pub/A14-B14/d10-transfer-all.tsv" &
full=$!
rc=0
for task in "$replay" "$menu" "$full"; do wait "$task" || rc=1; done
if (( rc )); then exit "$rc"; fi
one targeted "$pub/A14-B14/d10-transfer-targeted.tsv"
