#!/usr/bin/env bash
# One pinned warm continuation. Only the R18 leader enters the optimizer.
set -euo pipefail
export LC_ALL=C
(( $# == 6 )) || { echo "usage: $0 ARCHIVE_ROOT BIN OUT CPU {single|split} {calls|clock|protected}" >&2; exit 1; }
A=$(realpath -e -- "$1")
B=$(realpath -e -- "$2")
mkdir -p "$3"
O=$(realpath -e -- "$3")
cpu=$4 arm=$5 mode=$6
[[ $cpu =~ ^[0-9]+$ && $arm =~ ^(single|split)$ && $mode =~ ^(calls|clock|protected)$ ]]
S=$A/larch3-r18.5ojYkZo9/cold/Startmat/solution
src=$S/optimization/search/spr-leader.pb
[[ $(sha256sum < "$src" |cut -d' ' -f1) == 7c00fa24d7a3333d33ee7b3adff61c63ac717bea38199cc86983902bbaa5aa3f ]]
taskset -pc "$cpu" "$BASHPID" >/dev/null
dest=$O/$mode-$arm
mkdir "$dest"
taskset -pc "$BASHPID" > "$dest/affinity"
rounds=6 seconds=600
if [[ $mode == calls ]]; then
    # Compare three direct menus with one per branch and one after exchange.
    # A flat direct cycle, identical partitions or a cap may shorten either.
    rounds=3 seconds=1200
    if [[ $arm == split ]]; then rounds=1; fi
fi
sha256sum -- "$B" "$src" > "$dest/inputs.sha256"
cmd=("$B" optimize --refine --source "$src" --threads 1 --memory-mib 8192 --literal-start
     --founder-arm "$arm" --founder-work 30000000000 --founder-rounds "$rounds"
     --seconds "$seconds" --seed 799403361 --out "$dest/run")
printf '%q ' taskset -c "$cpu" env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "$dest/invoke.cmd"
echo >> "$dest/invoke.cmd"
date -u > "$dest/start"
rc=0
TIMEFORMAT='%3R %3U %3S'
{ time env -i PATH=/nonexistent LC_ALL=C "${cmd[@]}" > "$dest/stdout" 2> "$dest/stderr" || rc=$?; } 2> "$dest/time"
date -u > "$dest/end"
echo "$rc" > "$dest/code"
cat "$dest/time" "$dest/stdout" "$dest/stderr"
[[ $rc == 0 || $rc == 3 ]]
cmp "$src" "$dest/run/source.pb"
sha256sum --quiet -c "$dest/inputs.sha256"
(cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
