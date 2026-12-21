#!/usr/bin/env bash
# Independent negative checks against a fresh signed forecast, never against archived plans.
set -euo pipefail
export LC_ALL=C
if (( $# != 2 )); then
  echo "usage: $0 TOOL NEW_DIR" >&2
  exit 2
fi
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tool=$(realpath -e -- "$1")
out=$2
mkdir -- "$out"
run() { "$here/a14_case.sh" "$tool" d2 "$@" --pair-focus 99,107,109; }
expect_failure() {
  if "$@" >"$out/rejected.log" 2>&1; then
    echo "Expected failure: $*" >&2
    exit 1
  fi
}
# Even the full menu can be unaffordable. Keep each initial box intact.
opts=(--sweep signed --probe-work 1)
run produce "$out/tiny" "${opts[@]}"
run verify "$out/tiny" "${opts[@]}"
awk -F '\t' 'NR>1 && ($9 != 0 || $11 != 1 || ("x" $12) != ("x" $14)) {exit 1}
             END {if(NR != 4) exit 1}' "$out/tiny/sweep.tsv"
expect_failure run produce "$out/bad" --sweep unknown
A14_WORK=1000 expect_failure run produce "$out/limited" "${opts[@]}"
[[ ! -e $out/bad && ! -e $out/limited ]]
opts=(--sweep signed --probe-work 25000000)
run produce "$out/signed" "${opts[@]}"
run verify "$out/signed" "${opts[@]}"
for name in sweep-menu.tsv sweep-cells.tsv sweep-boxes.tsv sweep-best.tsv; do
  file=$out/signed/$name
  cp -- "$file" "$out/saved"
  awk -F '\t' 'BEGIN {OFS="\t"} NR==2 {$NF=$NF "1"} {print}' "$out/saved" > "$file"
  expect_failure run verify "$out/signed" "${opts[@]}"
  mv -- "$out/saved" "$file"
done
run verify "$out/signed" "${opts[@]}"
