#!/usr/bin/env bash
# Four two-round restart pilots, one unrestricted control, one native race.
# No pilot directory, bound or numerical state feeds a sibling trial.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-restarts.sh --binary FILE --r7 DIR --out NEW_DIR [options]

  --cases d1,d3,d4                        Ordered subset of eligible cases.
  --arms proof,rows,basis,full,control,race   Ordered subset of treatments.
  --work 128000000000 --seconds 4800      Per control or race, one eighth per pilot.
  --verify-work 120000000000              Internal, split like production work.
  --memory-mib 4096                       Per process.
  --replay-work 120000000000 --replay-seconds 600   Per independent check.
  --cpus 0,2,4 --jobs 3                   Jobs default to CPU count or one.

Use the directory containing the pinned R7 banks. Each case reuses the
winning R7 opening selected in R8 and charges the three-opening prefix.
The race launches its own pilots inside the same native process.
HELP
}
die() { echo "benchmark-restarts: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && ! -L $1 && $(hash "$1") == "$2" ]] || die "changed or missing file $1"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
menu() {
    awk -v list="$1" -v pattern="$2" 'BEGIN{
        n=split(list,a,","); if(!n)exit 1
        for(i=1;i<=n;++i)if(a[i]!~pattern || seen[a[i]]++)exit 1
    }' || die "invalid or repeated entry in $1"
}

binary= banks= out= cases=d1,d3,d4 arms=proof,rows,basis,full,control,race
suite=r9 archive=
# The R10 driver supplies its comparison, archive and prediction helpers.
if [[ ${BASH_SOURCE[0]} != "$0" ]]; then suite=r10; arms=adaptive,rows,control,race; fi
work=128000000000 seconds=4800 internal=120000000000 memory=4096
external=120000000000 replay_seconds=600 cpus=() cpulist= jobs=
while (($#)); do
    case "$1" in -h|--help) if [[ $suite == r10 ]]; then adaptive_usage; else usage; fi; exit 0;; esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --r7) banks=$(realpath -e -- "$2/banks") ;;
        --r9) [[ $suite == r10 ]] || die 'use benchmark-adaptive-restarts.sh for --r9'
              archive=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --cases) cases=$2 ;;
        --arms) arms=$2 ;;
        --cpus)
            menu "$2" '^(0|[1-9][0-9]*)$'
            command -v taskset >/dev/null || die "missing taskset"
            cpulist=$2; IFS=, read -ra cpus <<< "$cpulist" ;;
        --work|--seconds|--verify-work|--memory-mib|--replay-work|--replay-seconds|--jobs)
            [[ $2 =~ ^[1-9][0-9]{0,13}$ ]] || die "invalid $1"
            case "$1" in
                --work) work=$2 ;;
                --seconds) seconds=$2 ;;
                --verify-work) internal=$2 ;;
                --memory-mib) memory=$2 ;;
                --replay-work) external=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
                --jobs) jobs=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -x $binary && -f $binary && -d $banks && -n $out ]] || die 'supply --binary, --r7 and --out'
menu "$cases" '^d[134]$'
if [[ $suite == r10 ]]; then menu "$arms" '^(adaptive|rows|control|race)$'
else menu "$arms" '^(proof|rows|basis|full|control|race)$'; fi
((work>=8 && seconds>=8 && internal>=8)) || die "pilots require positive allowances"
if [[ -n $cpulist ]]; then
    jobs=${jobs:-${#cpus[@]}}
    ((jobs<=${#cpus[@]})) || die "too few CPUs"
fi
jobs=${jobs:-1}
IFS=, read -ra labels <<< "$cases"
IFS=, read -ra policies <<< "$arms"
targets=$here/../docs/atg/horizons_intervals.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
pin "$here/ADAPTIVE.tsv" c971d1aa58858a3bc5b1794474cb93151124044ddacc487937208fe63c9ba2a6
pin "$banks/openings.sha256" 5491f6680fbbc8b5154df7fe17f68557df6f4c98b5f39fbfd62774f41b29373b
mkdir -- "$out" || die "output directory must be new"
tab binary_sha256 jobs cpus cases arms work verify_work seconds memory_mib replay_work replay_seconds > "$out/limits.tsv"
tab "$(hash "$binary")" "$jobs" "${cpulist:--}" "$cases" "$arms" "$work" "$internal" "$seconds" "$memory" \
    "$external" "$replay_seconds" >> "$out/limits.tsv"
sha256sum -- "$binary" "$banks/openings.sha256" "$targets" "$here"/{ADAPTIVE.tsv,benchmark-restarts.sh,bench-json.awk,benchmark-banks.object.awk} > "$out/pins.sha256"

# Freeze all three opening costs and the exact chosen input bytes. Absolute
# original paths in the reviewed registry are resolved by unique suffix.
import_file() {
    local digest
    digest=$(awk -v s="/banks/$id/$1" 'substr($0,length($0)-length(s)+1)==s {print $1; ++n} END{exit n!=1}' "$banks/openings.sha256")
    cp -- "$banks/$id/$1" "$2"
    pin "$2" "$digest"
    sha256sum -- "$2" >> "$out/pins.sha256"
}
tab case parent lower upper historical_lb r8_lb opening_work prefix_work prefix_verify_work \
    observations_sha256 reference_sha256 source_sha256 proof_sha256 state_sha256 > "$out/plan.tsv"
for id in "${labels[@]}"; do
    base=$out/$id
    mkdir "$base" "$base/parent"
    parent=challenger
    if [[ $id == d4 ]]; then parent=early; fi
    import_file openings.tsv "$base/openings.tsv"
    for file in source.pb proof.txt discovery.bin; do import_file "$parent/run/$file" "$base/parent/$file"; done
    import_file "$parent/run/RESULT.json" "$base/input.json"
    awk -F '\t' -v c="$id" -v p="$parent" 'BEGIN{OFS=FS}
        $1!=c {next}
        FILENAME==ARGV[1] {hist=$2; hi=$3; obs=$7; ref=$8; next}
        FILENAME==ARGV[2] {if($2!=hi || $3!=hist)exit 1; r8=$6; next}
        $2~/^(classic|early|challenger)$/ {
            if(seen[$2]++ || $6!=hi || $12!=$13+$14)exit 1
            n++; cost+=$12; checked+=$15
            if($2==p){lo=$5; one=$12; source=$28; proof=$23; state=$26}
        }
        END {
            if(n!=3 || !lo || !hi || !r8 || lo>r8 || r8>hist || hist>hi || !obs || !ref)exit 1
            print c,p,lo,hi,hist,r8,one,cost,checked,obs,ref,source,proof,state
        }' "$targets" "$here/ADAPTIVE.tsv" "$base/openings.tsv" >> "$out/plan.tsv"
done
tab worker cpu case arm > "$out/order.tsv"
row=0
for arm in "${policies[@]}"; do
    for id in "${labels[@]}"; do
        tab "$((row%jobs))" "${cpus[row%jobs]:--}" "$id" "$arm" >> "$out/order.tsv"
        ((++row))
    done
done
sha256sum -- "$out"/{order,plan,limits}.tsv >> "$out/pins.sha256"
if [[ $suite == r10 ]]; then adaptive_init; fi
read_case() {
    base=$out/$id
    read -r _ parent start upper historical r8 opening prefix prefix_verify obs ref source_sha parent_sha state_sha \
        < <(awk -v c="$id" '$1==c' "$out/plan.tsv")
    pin "$base/parent/source.pb" "$source_sha"
    pin "$base/parent/proof.txt" "$parent_sha"
    pin "$base/parent/discovery.bin" "$state_sha"
}
native() {
    local name=$1 rc=0 TIMEFORMAT=$'%R\t%U\t%S'
    shift
    printf '%q ' PATH=/nonexistent "$binary" "$@" > "$name.cmd"
    printf '\n' >> "$name.cmd"
    { time PATH=/nonexistent "$binary" "$@" > "$name.json" 2> "$name.stderr" || rc=$?; } 2> "$name.timing"
    tab "$id" "$arm" "$name" "$rc" "$(< "$name.timing")" >> timing.tsv
    [[ $rc == 0 || ( $name == certify && $rc == 3 ) ]] || die "$id/$arm $name exited $rc"
}
# The verifier sees only the literal source and proof text. Parent and all
# observed endpoints must agree with the historical observation identity.
replay() {
    local dir=$1 producer=$2 core result
    mkdir replay
    cp -- "$dir"/{proof.txt,source.pb} replay/
    native verify verify --certificate "$PWD/replay" --verify-work "$external" --seconds "$replay_seconds" --memory-mib "$memory"
    cmp -- replay/proof.txt "$dir/proof.txt"
    cmp -- replay/source.pb "$dir/source.pb"
    core='verified lower_available upper_available lower_bound upper_bound gap actual_ua proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
    result=$(fields verify.json "$core")
    [[ $(fields "$producer" "$core") == "$result" && $(fields verify.json status) == verified ]] || die "$id/$arm replay mismatch"
    read -r ok l u low high gap ua version src proof observed reference <<< "$result"
    [[ $ok == true && $l == true && $u == true && $src == "$source_sha" && $observed == "$obs" &&
       $reference == "$ref" && $low -ge $start && $low -le $high && $high -eq $upper && $gap -eq high-low ]] ||
        die "$id/$arm unexpected endpoint or identity"
    pin "$dir/proof.txt" "$proof"
    pin "$dir/source.pb" "$source_sha"
    replay_work=$(fields verify.json verify_work)
    ((replay_work<=external)) || die "$id/$arm replay exceeded its work cap"
}
tab case arm phase exit wall_s user_s system_s > "$out/timing.tsv"
for id in "${labels[@]}"; do
    read_case
    (
        cd "$base"
        arm=parent
        replay parent input.json
        [[ $low == "$start" && $proof == "$parent_sha" ]] || die "parent mismatch"
        cat timing.tsv >> "$out/timing.tsv"
        sha256sum -- "$PWD"/{verify.json,timing.tsv} >> "$out/pins.sha256"
    )
done

# Audit the native race separately from the independently reproduced pilots.
# An absent/unverified child can never contribute a score. A failed stage
# still consumes its whole allowance in the native ledger.
tab case stage attempted verified work_cap verify_cap work verify_work lower_bound proof_sha256 \
    prior_proof_sha256 status restored passes first_round_work first_round_lower second_round_work \
    second_round_lower projected_next_work > "$out/race.tsv"
audit_race() {
    local stage entered checked charged limit vlimit used billed part_i part_d lower digest prior stage_status details
    local stages=(proof rows basis full resume) choices='^(proof|rows|basis|full)$'
    local extra_parent=none extra_reason=- parent_digest parent_bound max_rounds divisor
    local -A digests=() bounds=()
    if [[ $arm == adaptive ]]; then stages=(full proof extra resume); choices='^(proof|full|extra)$'; fi
    local config row winner_sha= winner_lower= sum=0 sum_v=0 owner_sha= owner_lower= best=$start
    object certify.json restart_race > race.json
    config=$(fields race.json 'recipient published pilot_rounds work_limit verify_work_limit seconds')
    read -r recipient published rounds total_w total_v total_s <<< "$config"
    [[ $recipient =~ $choices && ( $published == "$recipient" || $published == resume ) &&
        $rounds == 2 && $total_w == "$cap" && $total_v == "$vcap" && $total_s == "$deadline" ]] || die "$id invalid race caps"
    if [[ $arm == adaptive ]]; then
        config=$(fields race.json 'extra_parent extra_reason')
        read -r extra_parent extra_reason <<< "$config"
        [[ $extra_parent =~ ^(proof|full|none)$ ]] || die "$id invalid extra parent"
    fi
    for stage in "${stages[@]}"; do
        object race.json "$stage" > "$stage.json"
        row=$(fields "$stage.json" 'attempted verified charged_full work_limit verify_work_limit work verify_work certify_work improvement_work')
        read -r entered checked charged limit vlimit used billed part_i part_d <<< "$row"
        ((used==part_i+part_d && used<=limit && billed<=vlimit)) || die "$id/$stage inconsistent charge"
        divisor=8 max_rounds=2 parent_digest=$parent_sha parent_bound=$start
        if [[ $arm == adaptive && $stage == full ]]; then divisor=2; fi
        if [[ $stage == extra && $entered == true ]]; then
            parent_digest=${digests[$extra_parent]:-} parent_bound=${bounds[$extra_parent]:-} max_rounds=1
            [[ -n $parent_digest ]] || die "$id extra pilot needs verified parent"
        fi
        if [[ $stage == resume ]]; then
            [[ -n $winner_sha && $winner_lower == "$best" ]] || die "$id lost best pilot"
            pilot_work=$sum pilot_verify=$sum_v
            ((limit<=cap-sum && vlimit<=vcap-sum_v)) || die "$id exceeded remaining cap"
        elif [[ $entered == true ]]; then
            ((limit==cap/divisor && vlimit==vcap/divisor)) || die "$id invalid pilot allowances"
        fi
        sum=$((sum+used)); sum_v=$((sum_v+billed))
        lower=- digest=- prior=- stage_status=- details=$(tab - - - - - - -)
        if [[ $checked == true ]]; then
            [[ $entered == true && $charged == false ]] || die "$id/$stage inconsistent status"
            row=$(fields "$stage.json" 'lower_bound upper_bound proof_sha256 prior_proof_sha256 starter_lower status')
            read -r lower end digest prior parent_lower stage_status <<< "$row"
            [[ $lower -ge $parent_lower && $lower -le $end && $end == "$upper" &&
               $stage_status != failed && $stage_status != rejected ]] || die "$id/$stage invalid child"
            details=$(fields "$stage.json" 'restored passes first_round_work first_round_lower second_round_work second_round_lower projected_next_work')
            read -r restored_stage stage_passes _ <<< "$details"
            if [[ $stage == resume ]]; then
                [[ $prior == "$winner_sha" && $parent_lower == "$winner_lower" && $published == resume ]] ||
                    die "$id continuation parent mismatch"
            else
                [[ $prior == "$parent_digest" && $parent_lower == "$parent_bound" && $stage_passes -le $max_rounds &&
                   ( $stage != proof || $restored_stage == false ) ]] || die "$id/$stage invalid pilot"
                digests[$stage]=$digest bounds[$stage]=$lower
                if ((lower>best)); then best=$lower; fi
            fi
            if [[ $stage == "$recipient" ]]; then winner_sha=$digest winner_lower=$lower; fi
            if [[ $stage == "$published" ]]; then owner_sha=$digest owner_lower=$lower; fi
        elif [[ $entered == true ]]; then
            [[ $charged == true && $used == "$limit" && $billed == "$vlimit" ]] || die "$id missing failed-stage charge"
        else
            ((used==0 && billed==0)) || die "$id charge for skipped stage"
        fi
        tab "$id" "$stage" "$entered" "$checked" "$limit" "$vlimit" "$used" "$billed" "$lower" "$digest" \
            "$prior" "$stage_status" "$details" >> race.tsv
        if [[ $arm == adaptive ]]; then adaptive_stage; fi
    done
    [[ $sum == "$production" && $sum_v == "$verified_work" && $owner_sha == "$proof" && $owner_lower == "$low" ]] ||
        die "$id race ledger disagrees with published result"
}

tab case arm parent parent_lower lower_bound upper_bound gain gap r8_lb historical_lb vs_r8 vs_history \
    work_cap work verify_cap verify_work replay_work prefix_work prefix_plus_work prefix_verify_work \
    pilot_work pilot_verify_work recipient published restore_policy restored checkpointed status passes \
    first_round_work first_round_lower second_round_work second_round_lower produce_s replay_s peak_bytes \
    proof_sha256 prior_proof_sha256 state_sha256 > "$out/results.tsv"
trial() (
    local id=$1 arm=$2 cap=$work deadline=$seconds vcap=$internal args=() policy=resume
    local recipient=- published=- pilot_work=0 pilot_verify=0 state=-
    read_case
    mkdir "$base/$arm"; cd "$base/$arm"
    case "$arm" in
        adaptive) args=(--adaptive-restart); policy=adaptive-restart ;;
        race) args=(--restart-race); policy=restart-race ;;
        control) ;;
        *) args=(--restore "$arm")
           if [[ $suite == r9 ]]; then
               args+=(--pilot-rounds 2)
               cap=$((work/8)); deadline=$((seconds/8)); vcap=$((internal/8))
           fi ;;
    esac
    if [[ -n $archive && ( $arm == control || $arm == race ) ]]; then
        archived_arm
    else
        native certify certify --resume "$base/parent" --out "$PWD/run" --work "$cap" --seconds "$deadline" \
            --verify-work "$vcap" --memory-mib "$memory" "${args[@]}"
    fi
    cmp -- certify.json run/RESULT.json
    replay run certify.json
    meta=$(fields certify.json 'starter_policy prior_proof_sha256 starter_lower work certify_work improvement_work verify_work peak_bytes')
    read -r starter prior initial production intake improve verified_work peak <<< "$meta"
    [[ $starter == "$policy" && $prior == "$parent_sha" && $initial == "$start" && $production -eq intake+improve &&
       $production -le $cap && $verified_work -le $vcap ]] || die "$id/$arm parent or work mismatch"
    object certify.json discovery > discovery.json
    info=$(fields discovery.json 'restore_policy restored checkpointed status passes first_round_work first_round_lower second_round_work second_round_lower')
    read -r mode restored saved status passes _ <<< "$info"
    [[ $status != failed && $status != rejected ]] || die "$id/$arm discovery $status"
    if [[ $arm == race || $arm == adaptive ]]; then
        audit_race
    elif [[ $suite == r10 ]]; then
        [[ $(fields discovery.json pilot_rounds) == 0 &&
           ( ( $arm == control && $mode == full ) || ( $arm == rows && $mode == rows ) ) ]] || die "$id/$arm expected unrestricted run"
    elif [[ $arm == control ]]; then
        [[ $mode == full ]] || die "$id unexpected default restore"
    else
        [[ $mode == "$arm" && $passes -le 2 && ( $mode != proof || $restored == false ) ]] || die "$id/$arm pilot mismatch"
        pilot_work=$production pilot_verify=$verified_work
    fi
    if [[ -f run/discovery.bin ]]; then state=$(hash run/discovery.bin); fi
    tab "$id" "$arm" "$parent" "$start" "$low" "$upper" "$((low-start))" "$gap" "$r8" "$historical" \
        "$((low-r8))" "$((low-historical))" "$cap" "$production" "$vcap" "$verified_work" "$replay_work" \
        "$prefix" "$((prefix+production))" "$prefix_verify" "$pilot_work" "$pilot_verify" "$recipient" \
        "$published" "$info" "$(cut -f1 certify.timing)" "$(cut -f1 verify.timing)" "$peak" "$proof" "$parent_sha" "$state" > result.tsv
    sha256sum -- "$PWD"/run/{source.pb,proof.txt,RESULT.json} "$PWD"/*.json "$PWD"/*.tsv "$PWD"/*.cmd "$PWD"/*.timing > files.sha256
    if [[ $state != - ]]; then sha256sum -- "$PWD/run/discovery.bin" >> files.sha256; fi
    echo "$id $arm checked $low .. $upper, work $production"
)

sha256sum --quiet -c "$out/pins.sha256"
pids=()
for ((worker=0;worker<jobs && worker<row;++worker)); do
    (
        if [[ -n $cpulist ]]; then taskset -cp "${cpus[worker]}" "$BASHPID" >/dev/null; fi
        while read -r slot cpu case_id treatment; do
            if [[ $slot == "$worker" ]]; then trial "$case_id" "$treatment"; fi
        done < "$out/order.tsv"
    ) &
    pids+=("$!")
done
bad=0
for pid in "${pids[@]}"; do wait "$pid" || bad=1; done
((bad==0)) || die "trial failed, inspect per-trial logs"
sha256sum --quiet -c "$out/pins.sha256"
while read -r slot cpu id arm; do
    [[ $slot != worker ]] || continue
    dest=$out/$id/$arm
    sha256sum --quiet -c "$dest/files.sha256"
    cat "$dest/files.sha256" >> "$out/trials.sha256"
    cat "$dest/result.tsv" >> "$out/results.tsv"
    cat "$dest/timing.tsv" >> "$out/timing.tsv"
    if [[ $arm == race ]]; then cat "$dest/race.tsv" >> "$out/race.tsv"; fi
    if [[ $arm == adaptive ]]; then cat "$dest/adaptive.tsv" >> "$out/adaptive.tsv"; fi
done < "$out/order.tsv"
if [[ $suite == r10 ]]; then adaptive_summary; return; fi
awk -F '\t' -v arms="$arms" -v labels="$cases" '
    BEGIN{OFS=FS; n=split(arms,a,","); m=split(labels,c,",")}
    NR==1 {next}
    {
        if(NF!=39 || seen[$1,$2]++)exit 1
        score[$1,$2]=$5; start[$1]=$4; r8[$1]=$9; hist[$1]=$10; spent[$1]+=$14
        if($2=="race")winner[$1]=$23
    }
    function val(id,p){return seen[id,p]?score[id,p]:"-"}
    END {
        print "case","parent_lower","proof","rows","basis","full","control","race","recipient","race_vs_control","r8_lb","historical_lb","all_new_work"
        for(i=1;i<=m;++i){
            id=c[i]; for(j=1;j<=n;++j)if(!seen[id,a[j]])exit 1
            delta=seen[id,"control"] && seen[id,"race"] ? score[id,"race"]-score[id,"control"] : "-"
            print id,start[id],val(id,"proof"),val(id,"rows"),val(id,"basis"),val(id,"full"),val(id,"control"),
                val(id,"race"),(winner[id]?winner[id]:"-"),delta,r8[id],hist[id],spent[id]
        }
    }
' "$out/results.tsv" > "$out/comparison.tsv"
sha256sum -- "$out"/{comparison,results,race,timing}.tsv "$out"/{pins,trials}.sha256 > "$out/outputs.sha256"
cat "$out/comparison.tsv"
