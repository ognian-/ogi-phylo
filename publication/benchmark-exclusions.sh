#!/usr/bin/env bash
# Matched d10 restart and repair trials, outside the production source set.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-exclusions.sh --binary FILE --r7 DIR --out NEW_DIR [options]

  --arms short-plain,short-cache,long-plain,long-cache   Default order, subsets allowed.
  --parts 5                    Short calls per arm. Each gets one part of the arm caps.
  --long-scale 1               Multiply node and pivot limits on long calls, range 1..64.
  --work 200000000000          Production work per arm.
  --verify-work 120000000000   Internal verification work per arm.
  --seconds 6000               Production watchdog seconds per arm.
  --memory-mib 4096            Per-process memory limit.
  --cpus 10,12                 One worker per listed CPU. Default one unpinned worker.
  --replay-work 120000000000 --replay-seconds 600   Each external check.
HELP
}
die() { echo "benchmark-exclusions: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "changed or missing $1"; }
state() { if [[ -s $1/discovery.bin ]]; then hash "$1/discovery.bin"; else printf '%s\n' -; fi; }

binary= r7= out= arms=short-plain,short-cache,long-plain,long-cache
parts=5 scale=1 work=200000000000 seconds=6000 internal=120000000000
memory=4096 external=120000000000 replay_seconds=600 cpus=(-)
while (($#)); do
    case "$1" in --help|-h) usage; exit 0;; esac
    (($# >= 2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --r7) r7=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --arms) arms=$2 ;;
        --cpus)
            [[ $2 =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die 'invalid CPU list'
            IFS=, read -ra cpus <<< "$2"
            printf '%s\n' "${cpus[@]}" | awk 'seen[$1]++{exit 1}' || die 'repeated CPU' ;;
        --work|--parts|--seconds|--memory-mib|--verify-work|--replay-work|--replay-seconds|--long-scale)
            [[ $2 =~ ^[1-9][0-9]{0,13}$ ]] || die "invalid $1"
            case "$1" in
                --work) work=$2 ;;
                --parts) parts=$2 ;;
                --seconds) seconds=$2 ;;
                --memory-mib) memory=$2 ;;
                --verify-work) internal=$2 ;;
                --replay-work) external=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
                --long-scale) scale=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -f $binary && -x $binary && -d $r7 && -n $out ]] || die 'expected --binary, --r7 and --out'
((parts >= 2 && parts <= 1024 && work >= parts && internal >= parts && seconds >= parts)) ||
    die 'expected 2..1024 parts with positive caps per part'
((scale <= 64)) || die 'invalid long scale'
[[ $arms =~ ^(long|short)-(plain|cache)(,(long|short)-(plain|cache))*$ ]] || die 'invalid arms'
IFS=, read -ra menu <<< "$arms"
printf '%s\n' "${menu[@]}" | awk 'seen[$1]++{exit 1}' || die 'repeated arm'

# These pins identify the specific 954-node prefix used by the R8 comparison.
source_sha=8119df47786d2768eb7de5e3050143c7f0d42d65d01a3340a751ec418658ef2e
proof_sha=9e5e153ddd91dde82309fb26acc54c8553bf2f6f631e09bf00d9707cbe02e754
state_sha=7ac7e17471d46180ebe65b351e9d5dc99f399ba76bd74d2990d39c5666f4a573
obs=9dee1385a249a4981b8738ccf75667685ec2e56bc58c67c6fbb9690767bbf282
ref=eb5406a41708339b9efbd6beaa203cef745a00be503d3faeff54b63223b5b7e1
origin=$r7/deeper/s2/run
pin "$origin/source.pb" "$source_sha"
pin "$origin/proof.txt" "$proof_sha"
pin "$origin/discovery.bin" "$state_sha"
mkdir -- "$out"
seed=$out/seed
mkdir "$seed"
cp -- "$origin"/{source.pb,proof.txt,discovery.bin} "$seed/"
pin "$seed/source.pb" "$source_sha"
pin "$seed/proof.txt" "$proof_sha"
pin "$seed/discovery.bin" "$state_sha"
tab arms work verify_work seconds memory_mib parts long_scale replay_work replay_seconds > "$out/limits.tsv"
tab "$arms" "$work" "$internal" "$seconds" "$memory" "$parts" "$scale" "$external" "$replay_seconds" >> "$out/limits.tsv"
tab worker cpu arm > "$out/order.tsv"
jobs=${#cpus[@]}
for i in "${!menu[@]}"; do
    slot=$((i % jobs))
    tab "$slot" "${cpus[slot]}" "${menu[i]}" >> "$out/order.tsv"
done
sha256sum -- "$binary" "$here"/{benchmark-exclusions.sh,benchmark-exclusions.awk,benchmark-banks.object.awk,bench-json.awk} \
    "$out"/{order,limits}.tsv "$seed"/* "$origin"/{proof.txt,source.pb,discovery.bin} > "$out/pins.sha256"

identity='verified lower_available upper_available ua_available globally_optimal lower_bound upper_bound actual_ua gap proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
sum='branch_work branch_ns branch_pivots branch_nodes branch_leaves branch_repairs branch_violations survivors reused_splits reused_leaves revalidated_leaves discarded_leaves replayed_leaf_work leaf_checks leaf_check_work distinct_leaves duplicate_leaves duplicate_work repair_leaves cached_leaves cached_work skipped_work'
diagnostic="status restored checkpointed branch_percent branch_scale branch_timeout branch_compact branch_proved branch_rows checkpoint_nodes checkpoint_leaves checkpoint_bytes checkpoint_advanced checkpoint_saturated checkpoint_truncated $sum"
columns="arm pass cpu work_cap verify_cap seconds parent_lower lower upper work verify_work replay_work elapsed_ns peak_bytes parent_proof proof parent_state state repeated $diagnostic"

# Neither RESULT.json nor discovery.bin is passed to the checker.
replay() {
    local dir=$1 rec=$2 reported data
    mkdir "$dir/replay"
    cp -- "$rec"/{source.pb,proof.txt} "$dir/replay/"
    local cmd=(env PATH=/nonexistent "$binary" verify --certificate "$dir/replay" --verify-work "$external"
               --seconds "$replay_seconds" --memory-mib "$memory")
    printf '%q ' "${cmd[@]}" > "$dir/check.cmd"
    "${cmd[@]}" > "$dir/checked.json" 2> "$dir/check.stderr" || die "failed replay $rec"
    cmp -- "$rec/source.pb" "$dir/replay/source.pb"
    cmp -- "$rec/proof.txt" "$dir/replay/proof.txt"
    data=$(fields "$dir/checked.json" "$identity")
    if [[ $rec != "$seed" ]]; then
        reported=$(fields "$dir/producer.json" "$identity")
        [[ $data == "$reported" ]] || die "replay disagrees with producer $rec"
    fi
    read -r valid have_lb have_ub have_ua optimal low high ua gap version src proof observed reference <<< "$data"
    [[ $valid == true && $have_lb == true && $have_ub == true && $have_ua == true &&
       $src == "$source_sha" && $observed == "$obs" && $reference == "$ref" &&
       $high == 629 && $ua == 0 && $low -ge 613 && $low -le $high && $gap -eq high-low ]] ||
        die "wrong d10 identity or endpoints $rec"
    pin "$rec/source.pb" "$src"
    pin "$rec/proof.txt" "$proof"
    data=$(fields "$dir/checked.json" 'verify_work status')
    read -r cost status <<< "$data"
    [[ $status == verified && $cost -le $external ]] || die "bad verifier accounting $rec"
    [[ $optimal == true && $gap == 0 || $optimal == false && $gap != 0 ]] || die "bad optimality $rec"
}
replay "$out" "$seed"
[[ $low == 613 && $proof == "$proof_sha" && $version == 6 ]] || die 'unexpected initial proof'
sha256sum -- "$out"/{checked.json,check.cmd,replay/*} >> "$out/pins.sha256"

run_arm() (
    local arm=$1 cpu=$2 chain=$out/$1 prior=$seed parent=$proof_sha prior_low=613 prior_state=$state_sha
    local count=1 factor=$scale mode=--revalidate
    [[ $arm != short-* ]] || { count=$parts; factor=1; }
    [[ $arm != *-cache ]] || mode=--leaf-cache
    mkdir "$chain"
    printf '%s\n' "${columns// /$'\t'}" > "$chain/progress.tsv"
    for ((pass=1; pass<=count; ++pass)); do
        dir=$chain/s$pass
        mkdir "$dir"
        # Allocate the remainder one unit at a time. Never roll unspent caps forward.
        cap=$((work/count + (pass <= work%count)))
        verify_cap=$((internal/count + (pass <= internal%count)))
        time_cap=$((seconds/count + (pass <= seconds%count)))
        pin "$prior/source.pb" "$source_sha"
        pin "$prior/proof.txt" "$parent"
        [[ $(state "$prior") == "$prior_state" ]] || die "wrong parent state $dir"
        cmd=(env PATH=/nonexistent "$binary" certify --resume "$prior" --out "$dir/run"
             --branch-bank compact --branch-percent 100 "$mode" --branch-scale "$factor"
             --work "$cap" --seconds "$time_cap" --verify-work "$verify_cap" --memory-mib "$memory")
        printf '%q ' "${cmd[@]}" > "$dir/cmd"
        rc=0
        "${cmd[@]}" > "$dir/producer.json" 2> "$dir/stderr" || rc=$?
        [[ $rc == 0 || $rc == 3 ]] || die "producer exit $rc, inspect $dir/stderr"
        cmp -- "$dir/producer.json" "$dir/run/RESULT.json"
        replay "$dir" "$dir/run"
        [[ $low -ge $prior_low && ($rc == 0 && $optimal == true || $rc == 3 && $optimal == false) ]] ||
            die "lost endpoint or wrong exit $dir"
        data=$(fields "$dir/producer.json" 'starter_policy prior_proof_sha256 work certify_work improvement_work verify_work elapsed_ns peak_bytes')
        read -r policy parent_pin used intake improve verified elapsed peak <<< "$data"
        [[ $policy == resume && $parent_pin == "$parent" && $used -eq intake+improve &&
           $used -le $cap && $verified -le $verify_cap ]] || die "wrong parent or work $dir"
        awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$dir/producer.json" > "$dir/discovery.json"
        metrics=$(fields "$dir/discovery.json" "$diagnostic")
        read -r status restored checkpointed percent actual_scale rest <<< "$metrics"
        [[ $status != failed && $status != rejected && $percent == 100 && $actual_scale == "$factor" ]] ||
            die "discovery $status or wrong policy $dir"
        next=$(state "$dir/run")
        same=false
        if [[ $next == "$prior_state" && $proof == "$parent" ]]; then same=true; fi
        tab "$arm" "$pass" "$cpu" "$cap" "$verify_cap" "$time_cap" "$prior_low" "$low" "$high" \
            "$used" "$verified" "$cost" "$elapsed" "$peak" "$parent" "$proof" "$prior_state" "$next" \
            "$same" "$metrics" >> "$chain/progress.tsv"
        sha256sum -- "$dir"/{run/*,replay/*,cmd,check.cmd,producer.json,checked.json,discovery.json} > "$dir/files.sha256"
        printf '%s/s%d verified %s .. %s, spent %s of %s\n' "$arm" "$pass" "$low" "$high" "$used" "$cap"
        if [[ $optimal == true ]]; then break; fi
        prior=$dir/run parent=$proof prior_low=$low prior_state=$next
    done
)

# A worker owns an entire chain. Every solver and every replay is a fresh process.
pids=()
for ((worker=0; worker<jobs && worker<${#menu[@]}; ++worker)); do
    (
        cpu=${cpus[worker]}
        if [[ $cpu != - ]]; then taskset -cp "$cpu" "$BASHPID" >/dev/null; fi
        for ((job=worker; job<${#menu[@]}; job+=jobs)); do
            run_arm "${menu[job]}" "$cpu"
        done
    ) &
    pids+=("$!")
done
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
((failed == 0)) || die 'incomplete experiment'
sha256sum --quiet -c "$out/pins.sha256" "$out"/*/s*/files.sha256
printf '%s\n' "${columns// /$'\t'}" > "$out/progress.tsv"
for arm in "${menu[@]}"; do
    tail -n +2 "$out/$arm/progress.tsv" >> "$out/progress.tsv"
done
awk -v work="$work" -v internal="$internal" -v parts="$parts" -v arms="$arms" -v totals="$sum" \
    -f "$here/benchmark-exclusions.awk" "$out/progress.tsv" > "$out/results.tsv"
sha256sum -- "$out"/{pins.sha256,results.tsv,progress.tsv} "$out"/*/progress.tsv "$out"/*/s*/files.sha256 > "$out/outputs.sha256"
cat "$out/results.tsv"
