#!/usr/bin/env bash
# Alter one inherited count, replace the same address twice, and then
# disguise the repeated domain with a fresh identifier.
set -euo pipefail
export LC_ALL=C
if (( $# < 2 || $# > 3 )); then
  echo "usage: $0 TOOL RUN [RESULTS_ROOT]" >&2
  exit 2
fi
tool=$(realpath -e -- "$1")
run=$(realpath -e -- "$2")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
if (( $# == 3 )); then
  export A14_DATA
  A14_DATA=$(realpath -e -- "$3")
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
priority=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
reject() {
  local name=$1 expected=$2
  if "$here/a14_case.sh" "$tool" d10 produce "$tmp/$name" --transfer "$tmp/$name.tsv" \
      --priority "$priority" > "$tmp/$name.log" 2>&1; then
    echo "$name accepted" >&2
    exit 1
  fi
  grep -F "$expected" "$tmp/$name.log"
  [[ ! -e $tmp/$name ]] && ! compgen -G "$tmp/$name.tmp.*" > /dev/null
}
awk -F '\t' 'BEGIN { OFS="\t" } NR==1 { print } NR==2 { $5=1; print; exit }' \
  "$run/input/mass.tsv" > "$tmp/count.tsv"
reject count "incorrect queue input count or chart"
awk -F '\t' 'NR==1 { print } NR==2 { print; print; exit }' "$run/input/mass.tsv" > "$tmp/repeat.tsv"
reject repeat "duplicate queue address"
awk -F '\t' 'BEGIN { OFS="\t" } NR==1 { print } NR==2 { print; $2++; print; exit }' \
  "$run/input/mass.tsv" > "$tmp/overlap.tsv"
reject overlap "queue subdomains not demonstrably disjoint"
