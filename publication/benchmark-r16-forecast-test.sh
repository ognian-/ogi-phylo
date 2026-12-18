#!/usr/bin/env bash
# Negative and chronology controls using previously sealed sets.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: test R15 R16 FORECAST CPU NEW_DIR' >&2; exit 1; }
d=$(realpath -e -- "$3")
e=$(realpath -e -- "$1")
s=$(realpath -e -- "$2")
taskset -cp "$4" $$ >/dev/null
mkdir -- "$5"
cd -- "$5"
reject(){
  local note=$1;shift
  if "$@" >"$note.log" 2>&1;then echo "unexpected acceptance: $note" >&2;exit 1;fi
  grep -q '^R16 ' "$note.log"
}
mkdir branch exact prices
(
  cd -- branch
  "$d/sibling" held "$s/repair/main/held/slacks.tsv"
  cp prediction.tsv original.tsv
  # Future records have no effect on any prior prediction.
  awk -F'\t' 'NR==1||$2<=3' "$s/repair/main/held/slacks.tsv" >short.tsv
  "$d/sibling" held short.tsv
  cmp prediction.tsv <(awk -F'\t' 'NR==1||$3<=3' original.tsv)
  sed '$d' short.tsv >truncated.tsv
  reject truncation "$d/sibling" held truncated.tsv
  awk -F'\t' 'BEGIN{OFS=FS} NR==2{$4=1;$7=1}{print}' short.tsv >invalid.tsv
  reject active "$d/sibling" held invalid.tsv
)
(
  cd -- exact
  cp "$d/audit"/{OLD.tsv,BATCH.tsv,*.txt} .
  mkdir -p exact all/run
  cp "$d/all/run/HISTORY.tsv" all/run/
  awk -F'\t' 'BEGIN{OFS=FS} NR>1&&!found&&$3!="0"{$3=0;found=1}{print}END{if(!found)exit 1}' "$d/audit/exact/all.dual" > exact/all.dual
  reject price "$d/audit/audit" "$PWD" "$e" all
  grep -q 'charge differs' price.log
  cp "$d/audit/exact/all.dual" exact/
  sed -i '$d' BATCH.tsv
  reject absent "$d/audit/audit" "$PWD" "$e" all
  grep -q 'missing complement' absent.log
)
(
  cd -- prices
  p=$d/cases/r16-d4-4-1
  cp "$p"/{*.txt,BATCH.tsv,panels.tsv} .
  # The first cover must satisfy all old inequalities before scoring.
  sed '2s/[^[:space:]]*$/-1/' "$p/prices.tsv" >prices.tsv
  IFS=$'\t' read -r r f <"$p/source.tsv"
  reject negative "$d/measure" case "$r/HISTORY.tsv" "$f"
  grep -q 'negative or absent cover' negative.log
)
printf '%s\n' 'time-prefix replay and five expected rejections passed'
