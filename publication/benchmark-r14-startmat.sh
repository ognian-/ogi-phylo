#!/usr/bin/env bash
# One matched trajectory. Pin one logical CPU and leave output directories
# separate so each process has its own timers and immutable parent.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-startmat: $*" >&2; exit 1; }
(( $# == 5 )) || die 'usage: benchmark-r14-startmat.sh BINARY R12 NEW_DIR {single|diverse|live|all} CPU'
bin=$(realpath -e -- "$1")
prior=$(realpath -e -- "$2")/startmat/founders
arm=$4 cpu=$5
[[ $cpu =~ ^(0|[1-9][0-9]*)$ ]] || die 'expected one CPU'
taskset -pc "$cpu" "$BASHPID" >/dev/null
seconds=3600 work=30000000000 rounds=6 extra=0
flags=()
case $arm in
    single|diverse|all) ;;
    live) extra=8000000000; flags=(--ablation-work "$extra") ;;
    *) die 'expected single, diverse, all or live' ;;
esac
source_file=$prior/search/spr-leader.pb
digest() { sha256sum < "$1" | cut -d' ' -f1; }
[[ -x $bin && $(digest "$source_file") == cf40275bfa8f934d32fd5f4847e0b7668a55f40e9d013d13756b24d0fcffbefc &&
   $(digest "$prior/search/LEDGER.jsonl") == 233cc8a3da56216bb92dd2359696a660bf062284cb9c9232c93bfa048a04671f ]] ||
    die 'unexpected leader or ledger'
mkdir -- "$3"
out=$(realpath -e -- "$3")
taskset -pc "$BASHPID" > "$out/affinity"
sha256sum -- "$bin" "$source_file" "$prior/RESULT.json" "$prior/search/LEDGER.jsonl" > "$out/inputs.sha256"
printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$arm" "$cpu" "$seconds" "$work" "$rounds" "$extra" > "$out/caps.tsv"
grep -F '"leader":true' "$prior/search/LEDGER.jsonl" > "$out/upstream-leader.jsonl"
cmd=("$bin" optimize --refine --founder-arm "$arm" --source "$source_file"
     --threads 1 --founder-rounds "$rounds" --founder-work "$work" --seconds "$seconds"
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
cmp -- "$source_file" "$out/run/source.pb"
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
cat "$out/time"
