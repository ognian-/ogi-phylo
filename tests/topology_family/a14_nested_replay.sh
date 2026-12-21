#!/usr/bin/env bash
# A partial d6 product or a checked answer for a different domain cannot certify a count.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL VERIFIED_REROOT_RESULT" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
reject() {
  local problem=$1
  shift
  if "$here/a14_case.sh" "$tool" d6 "$@" >"$tmp/stdout" 2>"$tmp/stderr"; then
    echo "accepted invalid result or ignored limit" >&2
    exit 1
  fi
  grep -q "$problem" "$tmp/stderr" || { cat "$tmp/stderr" >&2; exit 1; }
}
mkdir -- "$tmp/capped"
A14_WORK=7000000000 reject 'work limit reached' produce "$tmp/capped/out" --regions --reroot
test -z "$(find "$tmp/capped" -mindepth 1 -print -quit)"
cp -R -- "$2" "$tmp/check"
# Change only the price of the first key. Keep the summary and every margin.
awk 'BEGIN {FS=OFS="\t"} NR==2 {$4++} {print}' "$2/pool.tsv" >"$tmp/check/pool.tsv"
reject 'canonical replay differs' verify "$tmp/check" --regions --reroot
cp -- "$2/pool.tsv" "$tmp/check/pool.tsv"
reject 'canonical replay differs' verify "$tmp/check" --regions
# Remove the last complete event row.
sed '$d' "$2/events.tsv" >"$tmp/check/events.tsv"
reject 'canonical replay differs' verify "$tmp/check" --regions --reroot
echo "Checked late work exhaustion, altered price, changed exterior and missing event"
