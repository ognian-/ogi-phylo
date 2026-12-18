#!/usr/bin/env bash
# R11 completed-fit experiment. Native producers and separate replay on the
# same R7 parent bytes as the archived R10 rows and control trials.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
die() { echo "benchmark-completion: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && ! -L $1 && $(hash "$1") == "$2" ]] || die "digest mismatch for $1"; }
menu() {
    awk -v list="$1" -v pattern="$2" 'BEGIN{
        n=split(list,a,","); if(!n)exit 1
        for(i=1;i<=n;++i)if(a[i]!~pattern || seen[a[i]]++)exit 1
    }' || die "invalid or repeated entry in $1"
}
usage() {
    cat <<'HELP'
publication/benchmark-completion.sh --binary FILE --r7 DIR --r10 DIR --out NEW_DIR
  --cases d1,d3,d4 --arms restart,keep,integral,control,rows   Ordered subsets
  --cpus 0,2,4 --jobs 3      Jobs default to CPU count or one unpinned worker
  --work 128000000000 --verify-work 120000000000 --seconds 4800 --memory-mib 4096
  --replay-work 120000000000 --replay-seconds 600

Control and rows import the R10 baselines and require matched production limits.
Restart, keep and integral invoke fresh native producers. Every published
endpoint receives an isolated verification with the selected executable.
HELP
}
binary= banks= archive= out= cases=d1,d3,d4 arms=restart,keep,integral,control,rows
work=128000000000 internal=120000000000 seconds=4800 memory=4096
external=120000000000 replay_seconds=600 cpulist= cpus=() jobs=
while (($#)); do
    case "$1" in -h|--help) usage; exit 0;; esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --r7) banks=$(realpath -e -- "$2/banks") ;;
        --r10) archive=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --cases) cases=$2 ;;
        --arms) arms=$2 ;;
        --cpus)
            menu "$2" '^(0|[1-9][0-9]*)$'
            command -v taskset >/dev/null || die 'missing taskset'
            cpulist=$2; IFS=, read -ra cpus <<< "$cpulist" ;;
        --work|--seconds|--verify-work|--memory-mib|--jobs|--replay-work|--replay-seconds)
            [[ $2 =~ ^[1-9][0-9]{0,13}$ ]] || die "invalid $1"
            case "$1" in
                --work) work=$2 ;;
                --seconds) seconds=$2 ;;
                --verify-work) internal=$2 ;;
                --memory-mib) memory=$2 ;;
                --jobs) jobs=$2 ;;
                --replay-work) external=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -x $binary && -f $binary && -d $banks && -d $archive && -n $out ]] || die 'supply --binary --r7 --r10 --out'
menu "$cases" '^d[134]$'
menu "$arms" '^(restart|keep|integral|control|rows)$'
if [[ -n $cpulist ]]; then
    jobs=${jobs:-${#cpus[@]}}
    ((jobs<=${#cpus[@]})) || die "too few CPUs"
fi
jobs=${jobs:-1}
IFS=, read -ra labels <<< "$cases"
IFS=, read -ra policies <<< "$arms"
mkdir -- "$out" || die 'output directory must be new'
cp -- "$archive/SHA256SUMS" "$out/r10.sha256"
pin "$out/r10.sha256" 96401c930d055c4d6e46aaee3329da97f9bcc8068ea6f38587aeac1414133ef3
pin "$banks/openings.sha256" 5491f6680fbbc8b5154df7fe17f68557df6f4c98b5f39fbfd62774f41b29373b
pin "$here/TEMPORAL.tsv" d74c98a6934d23dfceb3405ad751d6bbb45780263f0b16feaac4a4257e08e49a
targets=$here/../docs/atg/horizons_intervals.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
import() {
    local digest
    digest=$(awk -v path="./adaptive/$1" '$2==path{print $1; ++n} END{exit n!=1}' "$out/r10.sha256")
    cp -- "$archive/adaptive/$1" "$2"
    pin "$2" "$digest"
}
for file in plan results limits; do import "$file.tsv" "$out/r10-$file.tsv"; done
if [[ $arms =~ control|rows ]]; then
    awk -v w="$work" -v v="$internal" -v s="$seconds" -v m="$memory" '
        NR==2 && $6==w && $7==v && $8==s && $9==m {ok=1} END{exit !ok}
    ' "$out/r10-limits.tsv" || die 'R10 production caps differ'
fi
exe_sha=$(hash "$binary")
tab binary_sha256 jobs cpus cases arms work verify_work seconds memory_mib replay_work replay_seconds > "$out/limits.tsv"
tab "$exe_sha" "$jobs" "${cpulist:--}" "$cases" "$arms" "$work" "$internal" "$seconds" "$memory" \
    "$external" "$replay_seconds" >> "$out/limits.tsv"
tab worker cpu case arm > "$out/order.tsv"
count=0
for arm in "${policies[@]}"; do
    for id in "${labels[@]}"; do
        tab "$((count%jobs))" "${cpus[count%jobs]:--}" "$id" "$arm" >> "$out/order.tsv"
        ((++count))
    done
done
sha256sum -- "$binary" "$banks/openings.sha256" "$targets" "$here"/{TEMPORAL.tsv,benchmark-completion.sh,bench-json.awk,benchmark-banks.object.awk} \
    "$out"/*.{sha256,tsv} > "$out/pins.sha256"

# Read only the preselected path from the archive and independently pin the
# original R7 bytes. Historical endpoints are evaluation labels only.
case_info() {
    base=$out/$id
    read -r _ parent start upper historical _ opening prefix prefix_verify obs ref source_sha parent_sha state_sha \
        < <(awk -v c="$id" '$1==c' "$out/r10-plan.tsv")
    r10=$(awk -v c="$id" -v u="$upper" -v h="$historical" '$1==c && $2==u && $3==h {print $6;ok=1} END{exit !ok}' "$here/TEMPORAL.tsv")
    awk -v c="$id" -v u="$upper" -v h="$historical" -v o="$obs" -v r="$ref" '
        $1==c && $2==h && $3==u && $5==0 && $7==o && $8==r {ok=1} END{exit !ok}' "$targets" || die "$id identity mismatch"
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
replay() {
    local dir=$1 producer=$2 result
    local core='verified lower_available upper_available lower_bound upper_bound gap actual_ua proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
    mkdir replay
    cp -- "$dir"/{proof.txt,source.pb} replay/
    native verify verify --certificate "$PWD/replay" --verify-work "$external" --seconds "$replay_seconds" --memory-mib "$memory"
    result=$(fields verify.json "$core")
    [[ $(fields "$producer" "$core") == "$result" && $(fields verify.json status) == verified ]] || die "$id/$arm replay mismatch"
    read -r ok l u low high gap ua version src proof observed reference <<< "$result"
    [[ $ok == true && $l == true && $u == true && $src == "$source_sha" && $observed == "$obs" &&
       $reference == "$ref" && $low -ge $start && $low -le $high && $high == "$upper" && $gap -eq high-low && $ua == 0 ]] ||
        die "$id/$arm invalid verified interval or identity"
    pin "$dir/proof.txt" "$proof"
    pin "$dir/source.pb" "$source_sha"
    cmp -- replay/proof.txt "$dir/proof.txt"
    cmp -- replay/source.pb "$dir/source.pb"
    replay_work=$(fields verify.json verify_work)
    ((replay_work<=external)) || die "$id/$arm replay over cap"
}
tab case arm phase exit wall_s user_s system_s > "$out/timing.tsv"
for id in "${labels[@]}"; do
    case_info
    mkdir "$base" "$base/parent"
    for file in proof.txt source.pb discovery.bin RESULT.json; do
        path=$id/$parent/run/$file
        digest=$(awk -v s="/banks/$path" 'substr($0,length($0)-length(s)+1)==s {print $1; ++n} END{exit n!=1}' "$banks/openings.sha256")
        dest=$base/parent/$file
        if [[ $file == RESULT.json ]]; then dest=$base/input.json; fi
        cp -- "$banks/$path" "$dest"
        pin "$dest" "$digest"
    done
    pin "$base/parent/discovery.bin" "$state_sha"
    (
        cd "$base"; arm=parent
        replay parent input.json
        [[ $low == "$start" && $proof == "$parent_sha" ]] || die "$id wrong R7 parent"
        cat timing.tsv >> "$out/timing.tsv"
        sha256sum -- "$PWD"/parent/* "$PWD"/{input.json,verify.json,timing.tsv} >> "$out/pins.sha256"
    )
done

tab case arm stage attempted verified work_cap verify_cap work verify_work certify_work improvement_work elapsed_ns \
    lower_bound starter_lower status restored checkpointed passes first_round_work first_round_lower second_round_work \
    second_round_lower startup_rows startup_columns startup_pivots first_round_pivots first_attempt_work interrupted_round \
    censored observed_work forecast_work forecast_fits proof_sha256 prior_proof_sha256 startup_work forecast_budget snapshot_pass start_pass > "$out/stages.tsv"
audit() {
    local config stage entered checked charged limit vlimit used billed intake search ns cap_s details
    local row l hi sha prior seed status restored saved passes winner= winner_lb= owner= owner_lb=
    local sum=0 sum_v=0 best=$start
    object certify.json restart_race > race.json
    config=$(fields race.json 'recipient published kept_live decision delay_work delay_verify_work delay_ns work_limit verify_work_limit seconds pilot_rounds')
    read -r recipient published live decision delay delay_v delay_ns cap vcap sec rounds <<< "$config"
    [[ $recipient =~ ^(rows|full)$ && ( $published == "$recipient" || $published == resume ) &&
       $cap == "$work" && $vcap == "$internal" && $sec == "$seconds" && $rounds == 1 ]] || die "$id/$arm race metadata"
    if [[ $live == true ]]; then
        [[ $arm == keep && ( $recipient != full || $published == full ) ]] || die "$id invalid live route"
    fi
    for stage in rows full resume; do
        object race.json "$stage" > "$stage.json"
        row=$(fields "$stage.json" 'attempted verified charged_full work_limit verify_work_limit work verify_work certify_work improvement_work elapsed_ns seconds')
        read -r entered checked charged limit vlimit used billed intake search ns cap_s <<< "$row"
        ((used==intake+search && used<=limit && billed<=vlimit && cap_s<=seconds)) || die "$id/$arm/$stage work charge"
        if [[ $entered == true ]]; then
            if [[ $stage == rows ]]; then
                ((limit==work/2 && vlimit==internal/2 && cap_s<=seconds/2)) || die "$id/$arm rows allocation"
            else
                ((limit==work-sum && vlimit==internal-sum_v)) || die "$id/$arm/$stage remainder"
            fi
            [[ $stage != resume || $live == false || $recipient != full ]] || die "$id live route resumed twice"
        fi
        if [[ $stage == rows ]]; then
            [[ $used == "$delay" && $billed == "$delay_v" && $ns == "$delay_ns" ]] || die "$id/$arm bad incumbent delay"
        elif [[ $stage == resume ]]; then
            [[ -n $winner && $winner_lb == "$best" ]] || die "$id/$arm lost winning pilot"
            pilot=$sum pilot_v=$sum_v
            if [[ $live == true && $recipient == full ]]; then pilot=$delay pilot_v=$delay_v; fi
        fi
        sum=$((sum+used)); sum_v=$((sum_v+billed))
        details=$(tab - - - - - - - - - - - - - - - - - - - - - - - - - -)
        if [[ $checked == true ]]; then
            [[ $entered == true && $charged == false ]] || die "$id/$arm/$stage inconsistent status"
            row=$(fields "$stage.json" 'lower_bound upper_bound proof_sha256 prior_proof_sha256 starter_lower status restored checkpointed passes')
            read -r l hi sha prior seed status restored saved passes <<< "$row"
            [[ $hi == "$upper" && $l -ge $seed && $l -le $hi && $status != failed && $status != rejected ]] ||
                die "$id/$arm/$stage invalid child"
            if [[ $stage == resume ]]; then
                [[ $prior == "$winner" && $seed == "$winner_lb" && $published == resume ]] || die "$id/$arm continuation parent"
            else
                [[ $prior == "$parent_sha" && $seed == "$start" && ( $passes -le 1 || ( $stage == full && $live == true ) ) ]] ||
                    die "$id/$arm invalid pilot"
                if ((l>best)); then best=$l; fi
            fi
            if [[ $stage == "$recipient" ]]; then winner=$sha winner_lb=$l; fi
            if [[ $stage == "$published" ]]; then owner=$sha owner_lb=$l; fi
            details=$(fields "$stage.json" 'lower_bound starter_lower status restored checkpointed passes first_round_work first_round_lower second_round_work second_round_lower startup_rows startup_columns startup_pivots first_round_pivots first_attempt_work interrupted_round censored observed_work forecast_work forecast_fits proof_sha256 prior_proof_sha256 startup_work forecast_budget snapshot_pass start_pass')
        elif [[ $entered == true ]]; then
            [[ $charged == true && $used == "$limit" && $billed == "$vlimit" ]] || die "$id/$arm failed stage charge"
        else
            ((used==0 && billed==0)) || die "$id/$arm skipped stage charge"
        fi
        tab "$id" "$arm" "$stage" "$entered" "$checked" "$limit" "$vlimit" "$used" "$billed" "$intake" "$search" "$ns" "$details" >> stages.tsv
    done
    [[ $sum == "$production" && $sum_v == "$verified_work" && $owner == "$proof" && $owner_lb == "$low" ]] ||
        die "$id/$arm stage ledger or publication mismatch"
}

tab case arm root_attempted root_proved root_target root_work root_pivots root_nodes root_pass \
    lower_bound branch_work branch_pivots branch_nodes branch_proved > "$out/integral.tsv"
tab case arm parent parent_lower lower_bound upper_bound gain gap r10_lb historical_lb vs_r10 vs_history \
    work verify_work replay_work prefix_work prefix_plus_work prefix_verify_work pilot_work pilot_verify_work \
    delay_work delay_verify_work delay_ns recipient published kept_live decision restore_policy restored checkpointed \
    status passes first_round_work first_round_lower second_round_work second_round_lower produce_s replay_s peak_bytes \
    proof_sha256 prior_proof_sha256 state_sha256 origin producer_sha256 > "$out/results.tsv"
trial() (
    local id=$1 arm=$2 args=() policy=resume origin=fresh producer=$exe_sha state=-
    local recipient=- published=- live=- decision=- pilot=0 pilot_v=0 delay=0 delay_v=0 delay_ns=0
    case_info
    pin "$base/parent/discovery.bin" "$state_sha"
    mkdir "$base/$arm"; cd "$base/$arm"
    if [[ $arm == rows || $arm == control ]]; then
        origin=adaptive/$id/$arm
        mkdir run
        for file in run/{proof.txt,source.pb,RESULT.json,discovery.bin} certify.{cmd,json,timing} verify.json; do
            dest=$file
            if [[ $file == verify.json ]]; then dest=original-verify.json; fi
            import "$id/$arm/$file" "$dest"
        done
        tab "$id" "$arm" archived_certify 3 "$(< certify.timing)" > timing.tsv
    else
        if [[ $arm == integral ]]; then args=(--restore rows --root-integral)
        else args=(--completion-restart "$arm"); policy=completion-$arm; fi
        native certify certify --resume "$base/parent" --out "$PWD/run" --work "$work" --verify-work "$internal" \
            --memory-mib "$memory" --seconds "$seconds" "${args[@]}"
    fi
    cmp -- certify.json run/RESULT.json
    replay run certify.json
    meta=$(fields certify.json 'starter_policy prior_proof_sha256 starter_lower work certify_work improvement_work verify_work peak_bytes')
    read -r starter prior initial production intake improve verified_work peak <<< "$meta"
    [[ $starter == "$policy" && $prior == "$parent_sha" && $initial == "$start" && $production -eq intake+improve &&
       $production -le $work && $verified_work -le $internal ]] || die "$id/$arm parent or work mismatch"
    object certify.json discovery > discovery.json
    info=$(fields discovery.json 'restore_policy restored checkpointed status passes first_round_work first_round_lower second_round_work second_round_lower')
    read -r mode restored saved status passes _ <<< "$info"
    [[ $status != failed && $status != rejected ]] || die "$id/$arm discovery $status"
    if [[ -f run/discovery.bin ]]; then state=$(hash run/discovery.bin); fi
    if [[ $origin != fresh ]]; then
        producer=$(awk -v c="$id" -v a="$arm" -v l="$low" -v u="$upper" -v w="$production" -v v="$verified_work" \
            -v p="$proof" -v parent="$parent_sha" -v state="$state" '
            $1==c && $2==a && $5==l && $6==u && $14==w && $16==v && $37==p && $38==parent && $39==state {print $43; n++}
            END{exit n!=1}' "$out/r10-results.tsv") || die "$id/$arm R10 ledger mismatch"
        [[ $(fields original-verify.json 'status proof_sha256') == "$(tab verified "$proof")" ]] || die "$id/$arm R10 check mismatch"
    fi
    case "$arm" in
        keep|restart) audit ;;
        integral|rows)
            [[ $mode == rows && $(fields discovery.json pilot_rounds) == 0 ]] || die "$id/$arm expected unrestricted rows"
            root=$(tab - - - - - - -)
            if [[ $arm == integral ]]; then
                root=$(fields discovery.json 'root_attempted root_proved root_target root_work root_pivots root_nodes root_pass')
            fi
            stats=$(fields discovery.json 'branch_work branch_pivots branch_nodes branch_proved')
            tab "$id" "$arm" "$root" "$low" "$stats" > integral.tsv ;;
        control) [[ $mode == full ]] || die "$id/control restore mismatch" ;;
    esac
    tab "$id" "$arm" "$parent" "$start" "$low" "$upper" "$((low-start))" "$gap" "$r10" "$historical" \
        "$((low-r10))" "$((low-historical))" "$production" "$verified_work" "$replay_work" "$prefix" \
        "$((prefix+production))" "$prefix_verify" "$pilot" "$pilot_v" "$delay" "$delay_v" "$delay_ns" \
        "$recipient" "$published" "$live" "$decision" "$info" "$(cut -f1 certify.timing)" "$(cut -f1 verify.timing)" \
        "$peak" "$proof" "$parent_sha" "$state" "$origin" "$producer" > result.tsv
    sha256sum -- "$PWD"/run/* "$PWD"/*.{cmd,json,tsv,timing} > files.sha256
    echo "$id $arm checked $low .. $upper, work $production"
)

sha256sum --quiet -c "$out/pins.sha256"
pids=()
for ((worker=0;worker<jobs && worker<count;++worker)); do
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
    case "$arm" in
        keep|restart) cat "$dest/stages.tsv" >> "$out/stages.tsv" ;;
        rows|integral) cat "$dest/integral.tsv" >> "$out/integral.tsv" ;;
    esac
done < "$out/order.tsv"

# Only resumed checkpoints can test the first-round completion forecast.
# A censored observation provides a cost floor and no observed integer gain.
awk -F '\t' '
    BEGIN{OFS=FS; print "case","arm","selected","decision","forecast_work","budget","fits","outcome",
        "observed_work","error_observed_minus_forecast","first_gain","resume_gain","restore_ok"}
    FNR==1 {next}
    FILENAME==ARGV[1] {k=$1 SUBSEP $2; win[k]=$24; reason[k]=$27; live[k]=$26; next}
    {
        if(NF!=38)exit 1
        k=$1 SUBSEP $2
        if($5=="true"){
            if($29=="true" && ($19!=0 || $31!=0))exit 1
            if($19 && $30!=$10+$19)exit 1
            fit=($31>0 && $31<=$36)?"true":"false"
            if($32!=fit)exit 1
        }
        if($3==win[k]){
            forecast=$31; budget=$36; fits=$32; checkpoint=$17; snapshot=$37
            aligned=($18>0 && $37==$38+$18 && $13==$20)
        }
        if($3!="resume")next
        error=first=final=observed=restore="-"
        outcome="unattempted"
        if(live[k]=="true" && win[k]=="full")outcome="live"
        else if($4=="true" && $5!="true")outcome="failed"
        else if($5=="true"){
            restore=checkpoint=="true" && $16=="true" && snapshot==$38 ? "true":"false"
            final=$13-$14
            if($29=="true"){outcome="censored"; observed=$30}
            else if($19>0){
                outcome="complete"; observed=$30; first=$20-$14
                if(restore=="true" && aligned && forecast>0)error=observed-forecast
            } else outcome="no-round"
        }
        print $1,$2,win[k],reason[k],forecast,budget,fits,outcome,observed,error,first,final,restore
    }
' "$out/results.tsv" "$out/stages.tsv" > "$out/forecasts.tsv"

# Compare observed prefixes before attributing a difference to continuing
# in-place. The full policy may finish many rounds after its first cut.
awk -F '\t' -v labels="$cases" '
    BEGIN{OFS=FS; n=split(labels,c,",")
          print "case","rows_same_receipt","rows_same_charge","full_same_caps","full_same_first",
                "restart_first_work","keep_first_work","restart_first_lb","keep_first_lb"}
    NR==1 || $5!="true" {next}
    $3=="rows" {receipt[$1,$2]=$33; spent[$1,$2]=$8 SUBSEP $9}
    $3=="full" {
        cap[$1,$2]=$6 SUBSEP $7
        if($19>0){w[$1,$2]=$19; lb[$1,$2]=$20; prefix[$1,$2]=$19 SUBSEP $20 SUBSEP $23 SUBSEP $24 SUBSEP $25 SUBSEP $26}
    }
    function same(t,i){return ((i,"restart") in t && (i,"keep") in t) ? (t[i,"restart"]==t[i,"keep"]?"true":"false") : "-"}
    function val(t,i,k){return ((i,k) in t) ? t[i,k] : "-"}
    END{for(i=1;i<=n;++i){d=c[i];print d,same(receipt,d),same(spent,d),same(cap,d),same(prefix,d),
            val(w,d,"restart"),val(w,d,"keep"),val(lb,d,"restart"),val(lb,d,"keep")}}
' "$out/stages.tsv" > "$out/prefixes.tsv"

awk -F '\t' -v labels="$cases" -v arms="$arms" '
    BEGIN{OFS=FS; m=split(labels,c,","); n=split(arms,a,",")}
    NR==1 {next}
    {
        if(NF!=44 || seen[$1,$2]++)exit 1
        score[$1,$2]=$5; start[$1]=$4; r10[$1]=$9; hist[$1]=$10
        if($43=="fresh") fresh[$1]+=$13
        else archived[$1]+=$13
    }
    function val(id,p){return seen[id,p]?score[id,p]:"-"}
    function diff(id,p,q){return seen[id,p]&&seen[id,q]?score[id,p]-score[id,q]:"-"}
    END {
        print "case","parent_lower","restart","keep","integral","control","rows","keep_vs_restart",
            "keep_vs_control","restart_vs_control","integral_vs_rows","r10_lb","historical_lb","fresh_work","archived_work"
        for(i=1;i<=m;++i){
            id=c[i]; for(j=1;j<=n;++j)if(!seen[id,a[j]])exit 1
            print id,start[id],val(id,"restart"),val(id,"keep"),val(id,"integral"),val(id,"control"),val(id,"rows"),
                diff(id,"keep","restart"),diff(id,"keep","control"),diff(id,"restart","control"),diff(id,"integral","rows"),
                r10[id],hist[id],fresh[id]+0,archived[id]+0
        }
    }
' "$out/results.tsv" > "$out/comparison.tsv"
sha256sum -- "$out"/{comparison,results,stages,integral,forecasts,prefixes,timing}.tsv "$out"/{pins,trials}.sha256 > "$out/outputs.sha256"
cat "$out/comparison.tsv"
