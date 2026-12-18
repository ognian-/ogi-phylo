#!/usr/bin/env bash
# Each prefix decision is shared across trials with the same predecessor.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo 'usage: roster BINARY R16 CPU NEW_DIR' >&2; exit 1; }
bin=$(realpath -e -- "$1")
r=$(realpath -e -- "$2/projections")
taskset -cp "$3" $$ >/dev/null
mkdir -- "$4"
o=$(realpath -e -- "$4")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
for key in new repeat;do
  seed=$r/compact-$key-paid/run
  "$here/benchmark-r17-forecast-choose.sh" "$bin" "$o/$key-0" "$seed"
  for mode in fixed stagger;do
    tail=tail; explore=explore
    if [[ $mode == fixed ]];then tail+=-fixed;explore+=-fixed;fi
    prev=$key-0; prefix=("$seed")
    schedule=(long-$mode "$tail" "$explore")
    if [[ $mode == stagger && $key == repeat ]];then schedule+=(r64 r80);fi
    t=0
    for step in "${schedule[@]}";do
      (( t+=16 ))
      path=$r/compact-$key-$step/run
      name=$key-$mode-$t
      printf '%s\t%s\t%s\n' "$name" "$o/$prev" "$path" >>"$o/roster.tsv"
      if (( t/16 < ${#schedule[@]} ));then
        prefix+=("$path")
        "$here/benchmark-r17-forecast-choose.sh" "$bin" "$o/$name" "${prefix[@]}"
      fi
      prev=$name
    done
  done
done
