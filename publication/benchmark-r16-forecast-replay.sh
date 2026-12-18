#!/usr/bin/env bash
# Rebuild the offline forecast results from archived price interventions
# and unfiltered producers. No native optimization runs are repeated.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo 'usage: replay R15 R16 CPU NEW_DIR' >&2; exit 1; }
e=$(realpath -e -- "$1")
s=$(realpath -e -- "$2")
cpu=$3
taskset -cp "$cpu" $$ >/dev/null
mkdir -- "$4"
o=$(realpath -e -- "$4")
a=$s/forecast
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
p=$here/benchmark-r16-forecast
tables=$here/../docs/atg/origins/r16-forecast
build(){
    "${CXX:-g++}" -std=c++20 -Wall -Wextra -Wpedantic -O2 "$1" -o "$2"
}
build "$p.cpp" "$o/nominate"
build "$p-score.cpp" "$o/measure"
build "$p-support.cpp" "$o/support"
build "$p-branch.cpp" "$o/sibling"
mkdir "$o/exact"
build "$p-portable.cpp" "$o/exact/portable"
build "$here/benchmark-r15-contact-verify.cpp" "$o/exact/verify"
"$p-union.sh" "$e" "$o/union"
(cd -- "$o/union"
 ../nominate OLD.tsv BATCH.tsv
 sha256sum ../nominate OLD.tsv BATCH.tsv *.txt prices.tsv panels.tsv attempt.tsv > choices.sha256)
for name in all direct near attack-near;do
    ln -s "$a/$name" "$o/$name"
    cmp "$o/union/$name.txt" "$a/union/$name.txt"
done
"$p-escape.sh" "$o" "$cpu" "$o/escape" direct near
"$p-exact.sh" "$e" "$o" "$cpu" "$o/audit" "$a/audit/exact" all direct near attack-near
cmp "$o/audit/exact.tsv" "$tables-exact.tsv"
cmp "$o/audit/refits.tsv" "$tables-d1.tsv"
cmp "$o/escape/panels.tsv" "$tables-d1-panels.tsv"
cmp "$o/escape/attempt.tsv" "$tables-d1-attempts.tsv"
for d in d3 d4;do
    for term in base more tail;do
        "$p-plan.sh" "$o/nominate" "$e/growth/$d-$term" "r15-$d-$term" "$cpu" "$o/cases"
    done
    for depth in 1 2 4;do
        "$p-plan.sh" "$o/nominate" "$s/depth/$d/$depth-all/run" "r16-$d-$depth" "$cpu" "$o/cases"
    done
done
"$p-score.sh" "$o/measure" "$cpu" "$o/measured" "$o"/cases/r{15,16}-d[34]-*
for key in scores panels attempt;do cmp "$o/measured/$key.tsv" "$tables-$key.tsv";done
"$o/support" >"$o/support.tsv"
for t in "$o"/cases/r16-d[34]-4-1;do
    (cd -- "$t"; read -r r f <source.tsv; "$o/support" "$(basename "$t")" "$r/HISTORY.tsv" "$f") >>"$o/support.tsv"
done
cmp "$o/support.tsv" "$tables-support.tsv"
(cd -- "$a/d4";sha256sum --quiet -c SHA256SUMS)
for arm in direct attack-near;do
    (cd -- "$a/d4/$arm";sha256sum --quiet -c SHA256SUMS)
    line=$(cd "$o/cases/r16-d4-4-1";"$o/measure" fit r16-d4-4-1 "$arm" "$a/d4/$arm")
    [[ $line == "$(awk -v arm="$arm" '$2==arm' "$tables-paired.tsv"|cut -f1-12)" ]]
done
"$p-plan.sh" "$o/nominate" "$s/complement/d1-control/run" r16-d1-control "$cpu" "$o/cases"
"$p-control.sh" "$e" "$s" "$o" "$cpu" "$o/control" "$a/control/control.dual"
for key in comparison rank violating control;do cmp "$o/control/$key.tsv" "$tables-$key.tsv";done
mkdir "$o/branches"
(cd "$o/branches"
 "$o/sibling" held "$s/repair/main/held/slacks.tsv" historical "$s/repair/main/historical/slacks.tsv"
 awk -f "$p-summary.awk" prediction.tsv > summary.tsv
 for key in columns prediction summary;do cmp "$key.tsv" "$tables-$key.tsv";done)
"$p-test.sh" "$e" "$s" "$o" "$cpu" "$o/negative"
