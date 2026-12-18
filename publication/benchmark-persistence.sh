#!/usr/bin/env bash
# d10 matched sibling solves and prefix persistence, using independent native processes.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-persistence.sh --binary FILE --r7 DIR --out NEW_DIR [options]

  --regimes boxes,prefix            Comma-separated menu, subsets allowed.
  --policies measure,siblings,paired  Box policies in requested order.
  --prefixes standard,large,compact   Prefix policies in requested order.
  --search-policy siblings          Basis policy for prefix trials.
  --box-work 22000000000            One call per box policy.
  --work 200000000000               First call per prefix policy.
  --resume-work 22000000000         Second call per prefix policy.
  --branch-scale 64                 Multiplier for node and pivot limits.
  --verify-work 120000000000        Per producer and per independent verifier.
  --seconds 6000 --memory-mib 4096  Per producer. Replay gets 600s.
  --cpus 10,12                      One worker per listed CPU. Default serial.
HELP
}
die() { echo "benchmark-persistence: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
unique() { printf '%s\n' "$@" | awk 'seen[$1]++{exit 1}' || die 'duplicate selection'; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
binary= r7= out= regimes=boxes,prefix policies=measure,siblings,paired cpus=(-)
prefixes=standard,large,compact search=siblings scale=64
work=200000000000 box_work=22000000000 resume_work=22000000000
internal=120000000000 seconds=6000 memory=4096 replay_seconds=600
while (($#)); do
    case "$1" in --help|-h) usage; exit 0;; esac
    (($# >= 2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --r7) r7=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --policies) policies=$2 ;;
        --prefixes) prefixes=$2 ;;
        --search-policy) search=$2 ;;
        --regimes) regimes=$2 ;;
        --cpus)
            [[ $2 =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die 'invalid CPU list'
            IFS=, read -ra cpus <<< "$2"
            unique "${cpus[@]}" ;;
        --box-work|--resume-work|--branch-scale|--work|--seconds|--memory-mib|--verify-work)
            [[ $2 =~ ^[1-9][0-9]{0,13}$ ]] || die "invalid $1"
            case "$1" in
                --box-work) box_work=$2 ;;
                --resume-work) resume_work=$2 ;;
                --branch-scale) scale=$2 ;;
                --work) work=$2 ;;
                --seconds) seconds=$2 ;;
                --memory-mib) memory=$2 ;;
                --verify-work) internal=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -f $binary && -x $binary && -d $r7 && -n $out ]] || die 'expected --binary, --r7 and --out'
[[ $policies =~ ^(measure|siblings|paired|both)(,(measure|siblings|paired|both))*$ ]] || die 'invalid policies'
[[ $search =~ ^(measure|siblings|paired|both)$ ]] || die 'invalid search policy'
[[ $regimes =~ ^(boxes|prefix)(,(boxes|prefix))*$ ]] || die 'invalid regimes'
[[ $prefixes =~ ^(standard|large|compact)(,(standard|large|compact))*$ ]] || die 'invalid prefixes'
((scale <= 64)) || die 'invalid branch scale'
IFS=, read -ra rows <<< "$regimes"
IFS=, read -ra choices <<< "$policies"
IFS=, read -ra logs <<< "$prefixes"
unique "${rows[@]}"
unique "${choices[@]}"
unique "${logs[@]}"
external=$internal
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "changed or missing $1"; }
state() { if [[ -s $1/discovery.bin ]]; then hash "$1/discovery.bin"; else printf '%s\n' -; fi; }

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

tab arm cpu basis prefix work_cap resume_cap verify_cap seconds memory_mib scale > "$out/order.tsv"
jobs=${#cpus[@]}
menu=()
for regime in "${rows[@]}"; do
    if [[ $regime == boxes ]]; then
        selected=("${choices[@]}")
    else
        selected=("${logs[@]}")
    fi
    for name in "${selected[@]}"; do
        cpu=${cpus[${#menu[@]} % jobs]}
        arm=$regime-$name
        if [[ $regime == boxes ]]; then
            tab "$arm" "$cpu" "$name" standard "$box_work" 0 "$internal" "$seconds" "$memory" "$scale"
        else
            tab "$arm" "$cpu" "$search" "$name" "$work" "$resume_work" "$internal" "$seconds" "$memory" "$scale"
        fi >> "$out/order.tsv"
        menu+=("$arm")
    done
done
sha256sum -- "$binary" "$here"/{benchmark-persistence.sh,benchmark-banks.object.awk,bench-json.awk} \
    "$out/order.tsv" "$seed"/* "$origin"/{proof.txt,source.pb,discovery.bin} > "$out/pins.sha256"

identity='verified lower_available upper_available ua_available globally_optimal lower_bound upper_bound actual_ua gap proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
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

# Read only the flat numeric depth records of the validated native JSON.
bins=(0 1 2 3 4 8 16 32)
depth_keys='depth solves pivots restored cold changes replayed truncated'
basis_keys='sibling_snapshots sibling_restores sibling_fallbacks sibling_work growth_restores growth_fallbacks growth_work'
profile() {
    local dir=$1 json=$2 arm=$3 pass=$4
    local i=0 row metrics depth
    awk '
      {
        if (!match($0, /"depth_profile"[[:space:]]*:[[:space:]]*\[/)) exit 1
        list=substr($0,RSTART+RLENGTH)
        for(i=1;i<=8;i++) {
          if (i>1 && !sub(/^[[:space:]]*,/, "", list)) exit 1
          if (!match(list, /^[[:space:]]*\{[^{}]*\}/)) exit 1
          print substr(list,1,RLENGTH)
          list=substr(list,RLENGTH+1)
        }
        if (list !~ /^[[:space:]]*\]/) exit 1
      }' "$json" > "$dir/profile.jsonl" || die "invalid profile $dir"
    while IFS= read -r row; do
        metrics=$(fields - "$depth_keys" <<< "$row")
        depth=${metrics%%$'\t'*}
        [[ $depth == "${bins[i]}" ]] || die "invalid depth $dir"
        tab "$arm" "$pass" "$metrics"
        ((++i))
    done < "$dir/profile.jsonl" > "$dir/profile.tsv"
    [[ $i == 8 ]] || die "missing depth $dir"
}


paired='paired_attempts paired_completed paired_restored paired_equal paired_both_closed paired_parent_only paired_previous_only paired_shadow_work paired_shadow_pivots paired_parent_work paired_previous_work paired_parent_pivots paired_previous_pivots'
branch='branch_work branch_ns branch_pivots branch_nodes branch_leaves branch_rows branch_repairs branch_violations survivors survivor_work initial_splits initial_leaves reused_splits reused_leaves revalidated_leaves discarded_leaves replayed_leaf_work leaf_checks leaf_check_work distinct_leaves duplicate_leaves duplicate_work repair_leaves'
checkpoint='checkpoint_nodes checkpoint_leaves checkpoint_open checkpoint_bytes checkpoint_advanced checkpoint_repeats checkpoint_savings checkpoint_write_work repeated_leaves state_work'
flags='status basis_reuse prefix branch_percent branch_scale restored branch_compact checkpointed checkpoint_current branch_timeout branch_proved checkpoint_saturated checkpoint_truncated'
counts="$branch $checkpoint $basis_keys $paired"
columns="arm pass cpu parent_lower lower upper vs_613 vs_628 work_cap work certify_work improvement_work verify_work replay_work elapsed_ns peak_bytes parent_proof proof parent_state state $flags $counts"

trial() (
    local arm=$1 cpu=$2 chain=$out/$1 prior=$seed parent=$proof_sha prior_low=613 prior_state=$state_sha
    local basis=${1#*-} writer=standard cap=$box_work count=1
    if [[ $arm == prefix-* ]]; then
        basis=$search writer=${arm#*-} cap=$work count=2
    fi
    mkdir "$chain"
    for ((pass=1; pass<=count; ++pass)); do
        dir=$chain/s$pass
        mkdir "$dir"
        pin "$prior/source.pb" "$source_sha"
        pin "$prior/proof.txt" "$parent"
        [[ $(state "$prior") == "$prior_state" ]] || die "wrong parent state $dir"
        cmd=(env PATH=/nonexistent "$binary" certify --resume "$prior" --out "$dir/run"
             --branch-bank compact --branch-percent 100 --revalidate --branch-scale "$scale"
             --work "$cap" --seconds "$seconds" --verify-work "$internal" --memory-mib "$memory"
             --basis-reuse "$basis" --prefix "$writer")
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
           $used -le $cap && $verified -le $internal ]] || die "wrong parent or work $dir"
        awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$dir/producer.json" > "$dir/discovery.json"
        metrics=$(fields "$dir/discovery.json" "$flags $counts")
        read -r status choice format percent factor restored compact rest <<< "$metrics"
        [[ $status != failed && $status != rejected && $choice == "$basis" && $format == "$writer" &&
           $percent == 100 && $factor == "$scale" && $compact == true ]] || die "wrong policy or failure $dir"
        [[ $pass != 1 || $restored == true ]] || die "seed not restored $dir"
        next=$(state "$dir/run")
        profile "$dir" "$dir/discovery.json" "$arm" "$pass"
        tab "$arm" "$pass" "$cpu" "$prior_low" "$low" "$high" "$((low-613))" "$((low-628))" \
            "$cap" "$used" "$intake" "$improve" "$verified" "$cost" "$elapsed" "$peak" "$parent" "$proof" \
            "$prior_state" "$next" "$metrics" > "$dir/progress.tsv"
        sha256sum -- "$dir"/{run/*,replay/*,cmd,check.cmd,producer.json,checked.json,discovery.json,profile.jsonl,profile.tsv,progress.tsv} > "$dir/files.sha256"
        printf '%s/s%d verified %s .. %s, spent %s of %s\n' "$arm" "$pass" "$low" "$high" "$used" "$cap"
        if [[ $optimal == true ]]; then break; fi
        prior=$dir/run parent=$proof prior_low=$low prior_state=$next cap=$resume_work
    done
)

# A worker owns an entire chain. Every solver and every replay is a fresh process.
pids=()
for ((worker=0; worker<jobs && worker<${#menu[@]}; ++worker)); do
    (
        cpu=${cpus[worker]}
        if [[ $cpu != - ]]; then taskset -cp "$cpu" "$BASHPID" >/dev/null; fi
        for ((job=worker; job<${#menu[@]}; job+=jobs)); do
            trial "${menu[job]}" "$cpu"
        done
    ) &
    pids+=("$!")
done
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
((failed == 0)) || die 'incomplete experiment'
sha256sum --quiet -c "$out/pins.sha256" "$out"/*/s*/files.sha256
printf '%s\n' "${columns// /$'\t'}" > "$out/progress.tsv"
printf 'arm\tpass\t%s\n' "${depth_keys// /$'\t'}" > "$out/depth.tsv"
for arm in "${menu[@]}"; do
    cat "$out/$arm"/s*/progress.tsv >> "$out/progress.tsv"
    cat "$out/$arm"/s*/profile.tsv >> "$out/depth.tsv"
done

# Reconcile live traversals and charged shadow solves separately. Prefix
# counts are gauges, so compare them at handoff instead of adding them.
awk -v paired="$paired" -v counts="$counts" -v out="$out" '
function bad(reason) {print FILENAME ": " arm " " reason >"/dev/stderr"; failed=1; exit 1}
function value(field) {if (!(field in col)) bad("missing " field); return $(col[field])}
function rate(a,b) {return b ? sprintf("%.6f", a/b) : "-"}
BEGIN {
    FS=OFS="\t"
    CONVFMT=OFMT="%.0f"
    n=split(counts,numeric," ")
    m=split(paired,pairs," ")
    result="work_cap work verify_work replay_work elapsed_ns branch_work branch_pivots paired_shadow_pivots branch_nodes branch_leaves branch_repairs survivors checkpoint_write_work state_work replayed_leaf_work"
    r=split(result,sums," ")
    diag=out "/paired.tsv"
    handoff=out "/recovery.tsv"
    gsub(/ /,OFS,paired)
    gsub(/ /,OFS,result)
    print "arm","pass",paired,"neither_closed","previous_minus_parent_work","previous_minus_parent_pivots","parent_over_previous_work","parent_over_previous_pivots" > diag
    print "arm","restored","saved_nodes","saved_leaves","saved_bytes","initial_splits","initial_leaves","accepted_fraction","repeated_leaves","fresh_nodes","fresh_leaves","final_nodes","net_nodes","net_leaves","final_open","resume_work","resume_write_work","survivor_work" > handoff
    print "arm","calls","lower","upper","vs_613","vs_628",result,"first_survivor_work","peak_bytes","checkpoint_current","checkpoint_nodes","checkpoint_leaves","checkpoint_open","checkpoint_bytes","proof","state"
}
NR==FNR {
    if (FNR==1) next
    arm=$1
    key=$1 SUBSEP $2
    if (NF!=10 || $6+$7!=$4 || $8>$4 || $8>$5) bad("invalid depth bin")
    for (i=4;i<=10;i++) {
        if ($i !~ /^[0-9]+$/) bad("invalid depth count")
        depth[key,i]+=$i
    }
    next
}
FNR==1 {for(i=1;i<=NF;i++) col[$i]=i; width=NF; next}
{
    arm=$1
    key=$1 SUBSEP $2
    if (NF!=width || ++steps[arm]!=$2) bad("wrong row shape or order")
    for(i=1;i<=n;i++) if(value(numeric[i]) !~ /^[0-9]+$/) bad("invalid " numeric[i])
    if (depth[key,4]!=value("branch_nodes") || depth[key,5]+value("paired_shadow_pivots")!=value("branch_pivots") ||
        depth[key,9]!=value("reused_splits")+value("reused_leaves")) bad("profile totals disagree")
    if (value("paired_equal")>value("paired_restored") || value("paired_restored")>value("paired_completed") ||
        value("paired_completed")>value("paired_attempts")) bad("invalid pair counts")
    neither=value("paired_completed")-value("paired_both_closed")-value("paired_parent_only")-value("paired_previous_only")
    if (neither<0 || value("paired_previous_pivots")>value("paired_shadow_pivots") ||
        value("paired_parent_pivots")>depth[key,5] || value("paired_shadow_work")>value("branch_work")) bad("invalid paired charges")
    if (value("basis_reuse")=="paired") {
        printf "%s\t%s", arm,$2 > diag
        for(i=1;i<=m;i++) printf "\t%s", value(pairs[i]) > diag
        pw=value("paired_parent_work")
        sw=value("paired_previous_work")
        pp=value("paired_parent_pivots")
        sp=value("paired_previous_pivots")
        print "\t" neither,sw-pw,sp-pp,rate(pw,sw),rate(pp,sp) > diag
    } else if (value("paired_attempts") || value("paired_shadow_work") || value("paired_shadow_pivots")) bad("unexpected shadow solve")
    current=(value("checkpoint_current")=="true" && value("checkpointed")=="true" && value("state")!="-")
    if ($2==1) {
        saved[arm]=current ? value("checkpoint_nodes") : "-"
        closed[arm]=current ? value("checkpoint_leaves") : "-"
        bytes[arm]=current ? value("checkpoint_bytes") : "-"
    } else {
        splits=value("initial_splits")
        leaves=value("initial_leaves")
        known=(current && saved[arm]!="-")
        print arm,value("restored"),saved[arm],closed[arm],bytes[arm],splits,leaves,rate(splits+leaves,saved[arm]+0),
            value("repeated_leaves"),value("branch_nodes"),value("branch_leaves"),(current ? value("checkpoint_nodes") : "-"),
            (known ? value("checkpoint_nodes")-saved[arm] : "-"),(known ? value("checkpoint_leaves")-closed[arm] : "-"),
            (current ? value("checkpoint_open") : "-"),value("work"),value("checkpoint_write_work"),value("survivor_work") > handoff
    }
    if (!first[arm] && value("survivor_work")) first[arm]=cost[arm,"work"]+value("certify_work")+value("survivor_work")
    for (i=1;i<=r;i++) cost[arm,sums[i]]+=value(sums[i])
    if (value("peak_bytes")>peak[arm]) peak[arm]=value("peak_bytes")
    if (arm~/^prefix-/ && $2==1 && value("lower")!=value("upper")) next
    printf "%s\t%d\t%s\t%s\t%s\t%s", arm,$2,value("lower"),value("upper"),value("vs_613"),value("vs_628")
    for (i=1;i<=r;i++) printf "\t%.0f",cost[arm,sums[i]]
    print "\t" (first[arm] ? first[arm] : "-"),peak[arm],value("checkpoint_current"),value("checkpoint_nodes"),value("checkpoint_leaves"),
        value("checkpoint_open"),value("checkpoint_bytes"),value("proof"),value("state")
    complete[arm]=1
}
END {if(!failed) for (a in steps) if (!complete[a]) bad("incomplete chain " a)}
' "$out/depth.tsv" "$out/progress.tsv" > "$out/results.tsv"
sha256sum -- "$out"/{pins.sha256,results.tsv,depth.tsv,paired.tsv,recovery.tsv,progress.tsv} "$out"/*/s*/files.sha256 > "$out/outputs.sha256"
cat "$out/results.tsv"
