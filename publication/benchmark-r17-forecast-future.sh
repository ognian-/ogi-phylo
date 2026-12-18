#!/usr/bin/env bash
# Consume complete R17 outcomes as each trial closes. Optional polling
# only during acquisition. Never rate incomplete or interrupted outcomes.
set -euo pipefail
export LC_ALL=C
(( $# == 6 )) || { echo 'usage: future BINARY R16 PANEL PRECOMPUTED_PREFIXES CPU NEW_DIR' >&2; exit 1; }
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
panel=$(realpath -e -- "$3")
prior=$(realpath -e -- "$4")
taskset -cp "$5" $$ >/dev/null
mkdir -- "$6"
o=$(realpath -e -- "$6")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
for name in history slack paid plain periodic split carry reset;do
   trial=$panel/$name
   n=0
   while [[ ! -s $trial/outputs.sha256 ]] && (( n<${POLL:-0} ));do n=$((n+1));sleep 4;done
   [[ -s $trial/outputs.sha256 ]] || { echo "$name unavailable" >&2;exit 1; }
   (cd "$trial";sha256sum --quiet -c outputs.sha256)
   prev=$prior/repeat-stagger-16
   if [[ $name == carry || $name == reset ]];then prev=$o/after-split; fi
   printf '%s\t%s\t%s\n' "$name" "$prev" "$trial/run" > "$o/$name-roster.tsv"
   if [[ $name == split ]];then
      "$here/benchmark-r17-forecast-choose.sh" "$bin" "$o/after-split" \
        "$r/projections"/compact-repeat-{paid,long-stagger}/run "$trial/run"
   fi
   "$here/benchmark-r17-forecast-score.sh" "$bin" "$r/final/install/bin/larch3" "$5" \
      "$o/$name-roster.tsv" "$o/$name"
   printf '%s\n' "$name"
done
cd -- "$o"
for key in trials scores ablations;do
  awk 'NR==1||FNR!=1' {history,slack,paid,plain,periodic,split,carry,reset}/"$key.tsv" >"$key.tsv"
done
sha256sum -- {history,slack,paid,plain,periodic,split,carry,reset}/SHA256SUMS *.tsv >SHA256SUMS
