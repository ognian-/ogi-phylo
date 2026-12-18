#!/usr/bin/env bash
# Enter only complete, unfiltered histories. Decisions precede scoring.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: plan NOMINATE RUN NAME CPU OUTPUT' >&2; exit 1; }
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
tag=$3
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
taskset -cp "$4" $$ >/dev/null
mkdir -p -- "$5"
cd -- "$5"
h=$r/HISTORY.tsv
[[ $(awk -v keys='verified history_sha256' -f "$here/bench-json.awk" "$r/RESULT.json") == \
   "$(printf 'true\t%s' "$(sha256sum <"$h"|cut -d' ' -f1)")" ]]
read -r end frames < <(tail -1 "$h")
[[ $end == E && $frames =~ ^[1-9][0-9]*$ ]]
for ((f=1; f<frames; ++f));do
    t=$tag-$f
    "$here/benchmark-r15-forecast-plan.sh" "$bin" "$r" "$f" "$t"
    (
      cd -- "$t"
      sha256sum -- "$h" "$r/RESULT.json" "$here"/benchmark-r16-forecast{.cpp,-plan.md,-plan.sh} \
          PLAN.sha256 source.tsv > decision.sha256
      sha256sum --quiet -c PLAN.sha256 decision.sha256
    )
    printf '%s\t%s\t%s\t%s\t%s\n' "$t" "$r" "$f" "$(wc -l <"$t/BATCH.tsv")" "$(cat "$t/cost.tsv")"
done
