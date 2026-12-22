#!/usr/bin/env bash
# The prefix projection deliberately precedes forecasting. Later full histories
# are supplied to separate programs after the decision checksums are bound.
set -euo pipefail
export LC_ALL=C
if (( $# != 4 )); then
  echo "usage: $0 RESULTS_ROOT PRIMARY_FOUNDERS VALIDATION_FOUNDERS NEW_DIR" >&2
  exit 2
fi
root=$(realpath -e -- "$1")
primary=$(realpath -e -- "$2")
validation=$(realpath -e -- "$3")
mkdir -p "$4"
out=$(realpath -e -- "$4")
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tables=$here/../../publication/A17-B17
mkdir "$out/prefix" "$out/retention"
mkdir -p "$out/memory/prefix"
prefix() {
  awk -F'\t' 'NR==1 || ($2=="tbr" && $3<=16)' "$1/parent-history.tsv" >"$2/parent-history.tsv"
}
prefix "$primary" "$out/prefix"
prefix "$validation" "$out/memory/prefix"
p=$out/retention
v=$out/memory
python3 -B "$here/t17_retention.py" "$root" "$out/prefix" "$p"
cmp "$p/lock.tsv" "$tables/t17-retention-lock.tsv"
python3 -B "$here/t17_outcomes.py" "$root" "$primary" "$p"
python3 -B "$here/t17_survival.py" "$p"
python3 -B "$here/t17_retention.py" "$root" "$v/prefix" "$v" --first 33201
python3 -B "$here/t17_memory.py" "$root" "$v"
cmp "$v/archive-lock.tsv" "$tables/t17-memory-lock.tsv"
cp "$validation/parent-history.tsv" "$v/"
python3 -B "$here/t17_memory_outcomes.py" "$root" "$v"
python3 -B "$here/t17_floor.py" "$root" "$v"
for name in owners summary ranks turnover; do
  cmp "$p/$name.tsv" "$tables/t17-retention-$name.tsv"
done
for name in memory archive-cover floor; do
  cmp "$v/$name.tsv" "$tables/t17-$name.tsv"
done
