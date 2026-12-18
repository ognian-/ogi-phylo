#!/usr/bin/env bash
# Score a complete precomputed roster. Never replace a decision.
set -euo pipefail
export LC_ALL=C
(( $# >= 4 )) || { echo 'usage: score EXEC CPU NEW_DIR PLAN...' >&2; exit 1; }
bin=$(realpath -e -- "$1")
taskset -cp "$2" $$ >/dev/null
mkdir -- "$3"
o=$(realpath -e -- "$3")
shift 3
sha256sum -- "$bin" >"$o/inputs.sha256"
"$bin" >"$o/scores.tsv"
for plan;do
    t=$(basename -- "$plan")
    sha256sum -- "$plan"/decision.sha256 >>"$o/inputs.sha256"
    (
      cd -- "$plan"
      sha256sum --quiet -c PLAN.sha256 inputs.sha256 decision.sha256
      IFS=$'\t' read -r r f < source.tsv
      "$bin" "$t" "$r/HISTORY.tsv" "$f" >>"$o/scores.tsv"
      for file in panels attempt; do
        awk -v t="$t" 'NR==1{print "case\t" $0; next} {print t "\t" $0}' "$file.tsv" >>"$o/$file.tmp"
      done
    )
done
for file in panels attempt;do
    awk 'NR==1||$1!="case"' "$o/$file.tmp" >"$o/$file.tsv"
done
sha256sum --quiet -c "$o/inputs.sha256"
(cd -- "$o"; sha256sum -- inputs.sha256 *.tsv > SHA256SUMS)
