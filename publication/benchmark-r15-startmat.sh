#!/usr/bin/env bash
# Execute one pinned fresh refinement. Search work includes assignment.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r15-startmat: $*" >&2; exit 1; }
(( $# >= 6 && $# <= 9 )) || die 'usage: benchmark-r15-startmat.sh BINARY TREE SHA256 NEW_DIR CPU ARM [WORK [ROUNDS [literal]]]'
bin=$(realpath -e -- "$1")
tree=$(realpath -e -- "$2")
cpu=$5 arm=$6 work=${7-12000000000} rounds=${8-3} extra=0
seconds=3600
flags=()
[[ $arm == single || $arm == protected ]] || die 'unknown arm'
[[ $cpu =~ ^[0-9]+$ && $work =~ ^[1-9][0-9]*$ && $rounds =~ ^[1-9][0-9]*$ ]] || die 'invalid budget'
if (( $# == 9 )); then
    [[ $9 == literal && $arm == single ]] || die "expected single and literal"
    flags=(--literal-start)
fi
taskset -pc "$cpu" "$BASHPID" >/dev/null
[[ $(sha256sum < "$tree" | cut -d' ' -f1) == "$3" ]] || die 'wrong parent'
mkdir -- "$4"
out=$(realpath -e -- "$4")
taskset -pc "$BASHPID" > "$out/affinity"
sha256sum -- "$bin" "$tree" > "$out/inputs.sha256"
printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$arm" "$cpu" "$seconds" "$work" "$rounds" "$extra" > "$out/caps.tsv"
cmd=("$bin" optimize --refine --founder-arm "$arm" --source "$tree" --threads 1
     --founder-rounds "$rounds" --founder-work "$work" --seconds "$seconds"
     --memory-mib 8192 "${flags[@]}" --out "$out/run")
printf '%q ' taskset -c "$cpu" env PATH=/nonexistent "${cmd[@]}" > "$out/invoke.cmd"
echo >> "$out/invoke.cmd"
ulimit -t "$seconds"
date -u > "$out/start"
TIMEFORMAT='%3R %3U %3S'
rc=0
{ time PATH=/nonexistent "${cmd[@]}" > "$out/stdout" 2> "$out/stderr" || rc=$?; } 2> "$out/time"
date -u > "$out/end"
echo "$rc" > "$out/code"
[[ $rc == 0 || $rc == 3 ]] || die "$arm failed with exit $rc"
cmp -- "$tree" "$out/run/source.pb"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
cat "$out/time"
