#!/usr/bin/env bash
# d10 basis experiments. Each trial is one independently verified long call.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-pivots.sh --binary FILE --r7 DIR --out NEW_DIR [options]

  --policies measure,siblings,both     Default order. Subsets allowed.
  --regimes pivots,work                Both by default. Subsets allowed.
  --pivot-work 200000000000            Production cap at --branch-scale 5.
  --work 22000000000                   Production cap at --branch-scale 64.
  --verify-work 120000000000           Verification cap per call.
  --seconds 6000 --memory-mib 4096     Per producer. External replay gets 600s.
  --cpus 10,12                         One worker per listed CPU. Default serial.
HELP
}
die() { echo "benchmark-pivots: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
unique() { printf '%s\n' "$@" | awk 'seen[$1]++{exit 1}' || die 'duplicate selection'; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
binary= r7= out= regimes=pivots,work policies=measure,siblings,both cpus=(-)
pwork=200000000000 work=22000000000 internal=120000000000 seconds=6000 memory=4096
while (($#)); do
    case "$1" in --help|-h) usage; exit 0;; esac
    (($# >= 2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --r7) r7=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --policies) policies=$2 ;;
        --regimes) regimes=$2 ;;
        --cpus)
            [[ $2 =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die 'invalid CPU list'
            IFS=, read -ra cpus <<< "$2"
            unique "${cpus[@]}" ;;
        --pivot-work|--work|--seconds|--memory-mib|--verify-work)
            [[ $2 =~ ^[1-9][0-9]{0,13}$ ]] || die "invalid $1"
            case "$1" in
                --pivot-work) pwork=$2 ;;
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
[[ $policies =~ ^(measure|siblings|both)(,(measure|siblings|both))*$ ]] || die 'invalid policies'
[[ $regimes =~ ^(pivots|work)(,(pivots|work))*$ ]] || die 'invalid regimes'
IFS=, read -ra rows <<< "$regimes"
IFS=, read -ra choices <<< "$policies"
unique "${rows[@]}"
unique "${choices[@]}"
mkdir -- "$out"
mkdir "$out/commands"
jobs=${#cpus[@]}
menu=()
tab regime policy cpu branch_scale work_cap verify_cap seconds memory_mib > "$out/order.tsv"
for regime in "${rows[@]}"; do
    if [[ $regime == pivots ]]; then scale=5 cap=$pwork; else scale=64 cap=$work; fi
    for policy in "${choices[@]}"; do
        cpu=${cpus[${#menu[@]} % jobs]}
        tab "$regime" "$policy" "$cpu" "$scale" "$cap" "$internal" "$seconds" "$memory" >> "$out/order.tsv"
        arm=$regime-$policy
        menu+=("$arm")
        # Keep the R9 harness and its archived hashes intact. Forward all
        # verification calls unchanged and record the actual native argv.
        {
            printf '#!/bin/bash\nset -euo pipefail\nbinary=%q\npolicy=%q\nlog=%q\n' \
                "$binary" "$policy" "$out/commands/$arm"
            cat <<'EXEC'
[[ $PATH == /nonexistent ]]
if [[ $1 == certify ]]; then
    set -- "$@" --basis-reuse "$policy"
    kind=producer
elif [[ $1 == verify && $2 == --certificate ]]; then
    if [[ $3 == */long-plain/s1/replay ]]; then kind=check; else kind=seed; fi
else
    exit 2
fi
printf 'env PATH=/nonexistent %q ' "$binary" > "$log.$kind.cmd"
printf '%q ' "$@" >> "$log.$kind.cmd"
exec "$binary" "$@"
EXEC
        } > "$out/commands/$arm"
        chmod +x "$out/commands/$arm"
    done
done
sha256sum -- "$binary" "$here"/{benchmark-pivots.sh,benchmark-exclusions.sh,benchmark-exclusions.awk,benchmark-banks.object.awk,bench-json.awk} \
    "$out/order.tsv" "$out"/commands/* > "$out/pins.sha256"

# Read only the flat numeric depth records of the validated native JSON.
bins=(0 1 2 3 4 8 16 32)
depth_keys='depth solves pivots restored cold changes replayed truncated'
basis_keys='sibling_snapshots sibling_restores sibling_fallbacks sibling_work growth_restores growth_fallbacks growth_work'
profile() {
    local dir=$1 json=$2 regime=$3 policy=$4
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
        tab "$regime" "$policy" "$metrics"
        ((++i))
    done < "$dir/profile.jsonl" > "$dir/profile.tsv"
    [[ $i == 8 ]] || die "missing depth $dir"
}

selected='lower upper work_cap work verify_work replay_work elapsed_ns peak_bytes branch_scale branch_work branch_ns branch_pivots branch_nodes branch_leaves branch_repairs branch_violations survivors branch_rows branch_proved branch_timeout reused_splits reused_leaves revalidated_leaves discarded_leaves checkpoint_nodes checkpoint_leaves checkpoint_advanced checkpoint_bytes checkpoint_saturated checkpoint_truncated checkpointed state proof'
summary="regime policy cpu vs_613 vs_628 $basis_keys solves pivots restored cold changes replayed truncated $selected"

trial() (
    local arm=$1 cpu=$2 regime=${1%-*} policy=${1#*-} dir=$out/$1 factor cap data choice costs
    local affinity=()
    if [[ $regime == pivots ]]; then factor=5 cap=$pwork; else factor=64 cap=$work; fi
    if [[ $cpu != - ]]; then affinity=(--cpus "$cpu"); fi
    "$here/benchmark-exclusions.sh" --binary "$out/commands/$arm" --r7 "$r7" --out "$dir" \
        --arms long-plain --long-scale "$factor" --work "$cap" --seconds "$seconds" \
        --verify-work "$internal" --memory-mib "$memory" "${affinity[@]}" > "$out/$arm.log"
    local json=$dir/long-plain/s1/discovery.json
    data=$(fields "$json" "basis_reuse $basis_keys")
    read -r choice costs <<< "$data"
    [[ $choice == "$policy" ]] || die "unexpected policy $dir"
    profile "$dir" "$json" "$regime" "$policy"
    awk -v regime="$regime" -v policy="$policy" -v cpu="$cpu" -v costs="$costs" -v keys="$selected" '
        function bad(msg) {print FILENAME ": " msg > "/dev/stderr"; exit 1}
        function val(k) {if (!(k in col)) bad("missing " k); return $(col[k])}
        BEGIN {FS=OFS="\t"; n=split(keys,want," "); if (split(costs,x,"\t")!=7) bad("bad policy counters")}
        NR==FNR {
            if (NF!=10 || $1!=regime || $2!=policy) bad("bad profile row")
            for(i=4;i<=10;i++) {
                if ($i !~ /^[0-9]+$/) bad("invalid profile count")
                total[i]+=$i
            }
            if ($6+$7!=$4 || $8>$4 || $8>$5) bad("inconsistent profile bin")
            next
        }
        FNR==1 {for(i=1;i<=NF;i++) col[$i]=i; next}
        {
            if (val("restored")!="true" || val("branch_compact")!="true" || !total[4])
                bad("missing restored compact branch")
            if (total[4]!=val("branch_nodes") || total[5]!=val("branch_pivots") ||
                total[9]!=val("reused_splits")+val("reused_leaves")) bad("profile totals disagree")
            printf "%s\t%s\t%s\t%d\t%d", regime,policy,cpu,val("lower")-613,val("lower")-628
            for(i=1;i<=7;i++) {
                if (x[i] !~ /^[0-9]+$/) bad("invalid reuse metric")
                printf "\t%s", x[i]
            }
            for(i=4;i<=10;i++) printf "\t%.0f", total[i]
            for(i=1;i<=n;i++) printf "\t%s", val(want[i])
            print ""
        }
        END {if(FNR!=2) exit 1}
    ' "$dir/profile.tsv" "$dir/progress.tsv" > "$dir/summary.tsv" || die "profile failed $dir"
    sha256sum -- "$out/commands/$arm".{producer,check,seed}.cmd "$dir"/{profile.jsonl,profile.tsv,summary.tsv,outputs.sha256} > "$dir/profile.sha256"
    echo "$arm verified"
)

pids=()
for ((worker=0; worker<jobs && worker<${#menu[@]}; ++worker)); do
    (
        for ((job=worker; job<${#menu[@]}; job+=jobs)); do
            trial "${menu[job]}" "${cpus[worker]}"
        done
    ) &
    pids+=("$!")
done
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
((failed == 0)) || die 'incomplete experiment'
sha256sum --quiet -c "$out/pins.sha256" "$out"/*/{pins,profile,outputs}.sha256 "$out"/*/long-plain/s1/files.sha256
printf '%s\n' "${summary// /$'\t'}" > "$out/results.tsv"
printf 'regime\tpolicy\t%s\n' "${depth_keys// /$'\t'}" > "$out/depth.tsv"
for arm in "${menu[@]}"; do
    cat "$out/$arm/summary.tsv" >> "$out/results.tsv"
    cat "$out/$arm/profile.tsv" >> "$out/depth.tsv"
done
# Both fields of a comparison refer to one regime and the same frozen seed.
# Positive deltas mean the tested policy used or produced more than the base.
awk '
    BEGIN {
        FS=OFS="\t"
        n=split("lower work verify_work elapsed_ns peak_bytes branch_work branch_pivots branch_nodes checkpoint_nodes branch_repairs",delta," ")
        split("pivots work",r," ")
        split("measure siblings both",p," ")
    }
    NR==1 {
        printf "regime\tbase\tpolicy\tsame_proof\tsame_state"
        for(i=1;i<=n;i++) printf "\tdelta_%s", delta[i]
        print "\tbase_pivots_per_node\tpivots_per_node\tbase_branch_work_per_node\tbranch_work_per_node"
        for(i=1;i<=NF;i++) field[i]=$i
        next
    }
    {
        arm=$1 SUBSEP $2
        for(i=1;i<=NF;i++) value[arm,field[i]]=$i
    }
    END {
        for(j=1;j<=2;j++) for(k=1;k<=2;k++) for(l=k+1;l<=3;l++) {
            a=r[j] SUBSEP p[k]
            b=r[j] SUBSEP p[l]
            if (!value[a,"solves"] || !value[b,"solves"]) continue
            same=(value[a,"state"]=="-" || value[b,"state"]=="-" ? "-" : value[a,"state"]==value[b,"state"])
            printf "%s\t%s\t%s\t%d\t%s", r[j],p[k],p[l],value[a,"proof"]==value[b,"proof"],same
            for(i=1;i<=n;i++) printf "\t%.0f", value[b,delta[i]]-value[a,delta[i]]
            printf "\t%.6f\t%.6f\t%.3f\t%.3f\n", value[a,"pivots"]/value[a,"solves"],value[b,"pivots"]/value[b,"solves"],
              value[a,"branch_work"]/value[a,"solves"],value[b,"branch_work"]/value[b,"solves"]
        }
    }
' "$out/results.tsv" > "$out/comparison.tsv"
sha256sum -- "$out"/{pins.sha256,results.tsv,depth.tsv,comparison.tsv} "$out"/*/profile.sha256 > "$out/outputs.sha256"
cat "$out/results.tsv"
