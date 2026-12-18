#!/usr/bin/env bash
# Matched warm trajectories. Each arm gets one pinned CPU, the same
# process CPU and elapsed ceilings, and the same aggregate work cap.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-startmat: $*" >&2; exit 1; }
(( $# == 6 || $# == 7 )) || die 'usage: benchmark-r13-startmat.sh BINARY R12_ROOT NEW_DIR {pilot|leader|owner} CPU_SINGLE CPU_DIVERSE [CPU_ALL]'
bin=$(realpath -e -- "$1")
prior=$(realpath -e -- "$2")/startmat/founders
declare -A seen=()
for cpu in "$5" "$6" "${7:--}"; do
    [[ $cpu == - ]] && continue
    [[ $cpu =~ ^(0|[1-9][0-9]*)$ && ! ${seen[$cpu]+x} ]] || die 'expected distinct CPUs or - to skip an arm'
    seen[$cpu]=1
done
(( ${#seen[@]} )) || die 'no arms requested'
seconds=720 work=30000000000 rounds=6
case $4 in
    pilot) parent=founder-9.pb score=59497 sha=17ccfb56ad243164cf469b63563af86a50529d2d939cd03a8115cadb73237395
           seconds=240 work=12000000000 rounds=1 ;;
    leader) parent=search/spr-leader.pb score=59531 sha=cf40275bfa8f934d32fd5f4847e0b7668a55f40e9d013d13756b24d0fcffbefc ;;
    owner) parent=founder-2.pb score=59520 sha=f43846aa2a8ca92f250850256cec71b990e277a5a036a15ffa815a931c60ab34 ;;
    *) die 'expected pilot, leader or owner' ;;
esac
source_file=$prior/$parent
[[ -x $bin && $(sha256sum < "$source_file" | cut -d' ' -f1) == "$sha" ]] || die 'missing binary or wrong R12 parent'
mkdir -- "$3"
out=$(realpath -e -- "$3")
sha256sum -- "$bin" "$source_file" "$prior/RESULT.json" "$prior/search/LEDGER.jsonl" > "$out/inputs.sha256"
printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$4" "$score" "$seconds" "$work" "$rounds" "$sha" > "$out/parent.tsv"
grep -F '"leader":true' "$prior/search/LEDGER.jsonl" > "$out/upstream-leader.jsonl"
run_arm() (
    local arm=$1 cpu=$2 rc=0
    local -a cmd=( "$bin" optimize --refine --founder-arm "$arm" --source "$source_file"
        --threads 1 --founder-rounds "$rounds" --founder-work "$work" --seconds "$seconds"
        --memory-mib 8192 --out "$out/$arm" )
    printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$arm.cmd"
    echo >> "$out/$arm.cmd"
    echo "$cpu" > "$out/$arm.cpu"
    ulimit -t "$seconds"
    taskset -pc "$cpu" "$BASHPID" > "$out/$arm.affinity"
    date -u > "$out/$arm.start"
    TIMEFORMAT='%3R %3U %3S'
    { time PATH=/nonexistent "${cmd[@]}" > "$out/$arm.out" 2> "$out/$arm.err" || rc=$?; } 2> "$out/$arm.time"
    date -u > "$out/$arm.end"
    echo "$rc" > "$out/$arm.code"
    [[ $rc == 0 || $rc == 3 ]] || die "$arm failed with exit $rc"
    cmp -- "$source_file" "$out/$arm/source.pb"
)
pids=()
if [[ $5 != - ]]; then run_arm single "$5" & pids+=( "$!" ); fi
if [[ $6 != - ]]; then run_arm diverse "$6" & pids+=( "$!" ); fi
if [[ ${7:--} != - ]]; then run_arm all "$7" & pids+=( "$!" ); fi
status=0
for id in "${pids[@]}"; do wait "$id" || status=1; done
sha256sum --quiet -c "$out/inputs.sha256"
exit "$status"
