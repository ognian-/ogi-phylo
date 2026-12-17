#!/usr/bin/env bash
# Research experiment. Three starters, optional paid probes, one selection
# frozen before matched continuations. Only native replay establishes scores.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-adaptive.sh --binary FILE --r6 DIR --out NEW_DIR [options]

  --cases d1,d3,d4               Default shown, subsets allowed.
  --reuse DIR                    Verified original R7 banks opening archive.
  --work N --seconds N           Per start, defaults 30000000000 and 1200.
  --probe-work N --probe-seconds N  Per starter, defaults 0 (omit) and 1200.
  --resume-work N --resume-seconds N  Per final arm, 32000000000 and 1200.
  --states full,proof            Parent checkpoint offered or removed.
  --batches none,32,128,512,adaptive   Continuation menu per state.
  --no-baseline                  Skip full-budget cold single early control.
  --baseline FILE                Replace early with R6 automatic executable.
  --baseline-work N --baseline-seconds N  Reduce the control budget.
  --starter-work N --starter-seconds N  Fresh portfolio starters only.
  --branch-percent 0..99 --branch-bank full|compact --targeted
                                 Optional current-solver search controls.
  --verify-work N --memory-mib N Each native producer, 120000000000 and 4096.
  --replay-work N --replay-seconds N    External checker, 120000000000 and 600.
  --order 0|1                    Reverse the rotation with 1.
  --jobs N                       Concurrent calls, default 1 or CPU list size.
  --cpus 0,2,4                   Pin one worker per distinct CPU using taskset.
HELP
}
die() { echo "benchmark-adaptive: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "changed or missing file $1"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
executable() { [[ -x $1 && -f $1 ]] || die "expected executable $1"; realpath -e -- "$1"; }
binary= old= r6= out= cases=d1,d3,d4 order=0 jobs= cpulist= cpus=()
work=30000000000 seconds=1200 probe_work=0 probe_seconds=1200 resume_work=32000000000 resume_seconds=1200
control=early base_work= base_seconds= reuse= reuse_sha=-
batches=none,32,128,512,adaptive states=full,proof
starter_work= starter_seconds= branch= bank= targeted=0 internal=120000000000 memory=4096
external=120000000000 replay_seconds=600
while (($#)); do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --targeted) targeted=1; shift; continue ;;
        --no-baseline) control=none; shift; continue ;;
    esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --reuse) reuse=$(realpath -e -- "$2") ;;
        --batches) batches=$2 ;;
        --states) states=$2 ;;
        --probe-work) [[ $2 =~ ^(0|[1-9][0-9]{0,13})$ ]] || die "invalid probe budget"; probe_work=$2 ;;
        --binary) binary=$(executable "$2") ;;
        --baseline) old=$(executable "$2") ;;
        --r6) r6=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --cases) cases=$2 ;;
        --order) [[ $2 == 0 || $2 == 1 ]] || die "invalid order"; order=$2 ;;
        --branch-percent) [[ $2 =~ ^(0|[1-9][0-9]?)$ ]] || die "donor requires branch share below 100"; branch=$2 ;;
        --branch-bank) [[ $2 == full || $2 == compact ]] || die "invalid branch policy"; bank=$2 ;;
        --cpus)
            [[ $2 =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die "invalid CPU list"
            cpulist=$2
            IFS=, read -ra cpus <<< "$cpulist"
            printf '%s\n' "${cpus[@]}" | awk 'seen[$1]++{exit 1}' || die "repeated CPU" ;;
        --probe-seconds|--baseline-seconds|--baseline-work|--jobs|--work|--seconds|--starter-work|--starter-seconds|--resume-work|--resume-seconds|--verify-work|--memory-mib|--replay-work|--replay-seconds)
            [[ $2 =~ ^[1-9][0-9]{0,13}$ ]] || die "invalid $1"
            case "$1" in
                --probe-seconds) probe_seconds=$2 ;;
                --baseline-seconds) base_seconds=$2 ;;
                --baseline-work) base_work=$2 ;;
                --jobs) jobs=$2 ;;
                --work) work=$2 ;;
                --seconds) seconds=$2 ;;
                --starter-work) starter_work=$2 ;;
                --starter-seconds) starter_seconds=$2 ;;
                --resume-work) resume_work=$2 ;;
                --resume-seconds) resume_seconds=$2 ;;
                --verify-work) internal=$2 ;;
                --memory-mib) memory=$2 ;;
                --replay-work) external=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -n $binary && -d $r6 && -n $out ]] || die "supply --binary, --r6 and --out"
[[ -z $bank || $branch != 0 ]] || die "branch policy incompatible with zero share"
check_menu() {
    awk -v list="$1" -v pattern="$2" 'BEGIN {
        n=split(list,a,","); if(!n)exit 1
        for(i=1;i<=n;++i)if(a[i]!~pattern || seen[a[i]]++)exit 1
    }' || die "invalid or repeated menu entry in $1"
}
check_menu "$states" '^(full|proof)$'
check_menu "$batches" '^(none|32|128|512|adaptive)$'
IFS=, read -ra modes <<< "$states"
IFS=, read -ra transfers <<< "$batches"
total_cap=$((3*(work+probe_work)+resume_work))
total_seconds=$((3*(seconds+(probe_work?probe_seconds:0))+resume_seconds))
if [[ $control == none ]]; then
    [[ -z $old && -z $base_work && -z $base_seconds ]] || die "contradictory baseline options"
    base_work=0 base_seconds=0
else
    if [[ -n $old ]]; then control=automatic; fi
    base_work=${base_work:-$total_cap} base_seconds=${base_seconds:-$total_seconds}
    ((base_work<=total_cap && base_seconds<=total_seconds)) || die "baseline exceeds portfolio allowance"
fi
if [[ -n $reuse ]]; then
    pin "$reuse/openings.sha256" 5491f6680fbbc8b5154df7fe17f68557df6f4c98b5f39fbfd62774f41b29373b
    pin "$reuse/limits.tsv" 8be59f83d99667cb34d026565536a623788dbeca42bc67165966bdc1ae32b738
    [[ $work == 30000000000 && $seconds == 1200 && -z $starter_work && -z $starter_seconds ]] ||
        die "R7 requires its original opening caps"
    reuse_sha=$(awk 'NR==2 {print $1}' "$reuse/limits.tsv")
fi
if [[ -n $cpulist ]]; then
    jobs=${jobs:-${#cpus[@]}}
    ((jobs<=${#cpus[@]})) || die "too few CPUs"
    command -v taskset >/dev/null || die "taskset unavailable"
fi
jobs=${jobs:-1}
((${starter_work:-0}<=work && ${starter_seconds:-0}<=seconds*2/3)) || die "starter caps exceed opening budget"
binary_sha=$(hash "$binary")
old_sha=-
if [[ -n $old ]]; then old_sha=$(hash "$old"); fi
targets=$here/../docs/atg/horizons_intervals.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
pin "$r6/portfolio.tsv" 92d5c60fac983ab28886959a54525f0dd3830d6472810ad805222f005553b346
pin "$r6/all-scores.tsv" 21458674593318f520dc3c1d24952bf285648dd92c402d58c6513057a13008c0
mkdir -- "$out" || die "output directory must be new"
awk -v cases="$cases" '
    BEGIN {FS=OFS="\t"; n=split(cases,a,",")}
    FNR==1 {next}
    FILENAME==ARGV[1] {lo[$1]=$2; hi[$1]=$3; obs[$1]=$7; ref[$1]=$8; next}
    FILENAME==ARGV[2] {
        if ($2=="before/" $1 "-0") {
            if ($4!=hi[$1] || $7!=obs[$1] || $8!=ref[$1] || seen[$1]++) exit 1
            source[$1]=$9
        }
        next
    }
    {if($2==hi[$1] && $3==lo[$1]) best[$1]=$9}
    END {
        print "case","score","historical_lower","r6_lower","source_sha256","observations_sha256","reference_sha256"
        for(i=1;i<=n;i++) {
            c=a[i]
            if(c!~/^d[134]$/ || selected[c]++ || !best[c] || length(source[c])!=64) exit 1
            print c,hi[c],lo[c],best[c],source[c],obs[c],ref[c]
        }
    }
' "$targets" "$r6/portfolio.tsv" "$r6/all-scores.tsv" > "$out/plan.tsv" || die "invalid or duplicate case"
tab binary_sha256 old_sha256 opening_reuse_sha256 jobs cpus order work seconds probe_work probe_seconds \
    resume_work resume_seconds total_work total_seconds baseline baseline_work baseline_seconds \
    starter_work starter_seconds branch_percent verify_work replay_work replay_seconds memory_mib targeted \
    branch_bank states batches > "$out/limits.tsv"
tab "$binary_sha" "$old_sha" "$reuse_sha" "$jobs" "${cpulist:--}" "$order" "$work" "$seconds" "$probe_work" "$probe_seconds" \
    "$resume_work" "$resume_seconds" "$total_cap" "$total_seconds" "$control" "$base_work" "$base_seconds" \
    "${starter_work:--}" "${starter_seconds:--}" "${branch:--}" "$internal" "$external" "$replay_seconds" "$memory" \
    "$targeted" "${bank:--}" "$states" "$batches" >> "$out/limits.tsv"
sha256sum -- "$binary" "$here"/benchmark-adaptive.{sh,*.awk} "$here"/{bench-json,benchmark-banks.object,benchmark-certify-discovery}.awk \
    "$targets" "$r6/portfolio.tsv" "$r6/all-scores.tsv" "$out"/{plan,limits}.tsv > "$out/pins.sha256"
if [[ -n $old ]]; then sha256sum -- "$old" >> "$out/pins.sha256"; fi
if [[ -n $reuse ]]; then sha256sum -- "$reuse"/{limits.tsv,openings.sha256} >> "$out/pins.sha256"; fi
# Publish the complete opening and continuation order before any invocation.
mapfile -t todo < <(tail -n +2 "$out/plan.tsv")
read_case() {
    IFS=$'\t' read -r id upper target r6lower source_sha obs ref <<< "$1"
    base=$out/$id
}
for item in "${todo[@]}"; do
    read_case "$item"
    mkdir -- "$base"
    cp -- "$r6/before/$id-0/source.pb" "$base/input.pb"
    pin "$base/input.pb" "$source_sha"
    sha256sum -- "$base/input.pb" >> "$out/pins.sha256"
done
starts=(classic early challenger)
tab phase worker cpu case arm > "$out/order.tsv"
schedule() {
    local phase=$1 index pos arm row=0
    shift
    local arms=("$@") n=$#
    for ((pos=0;pos<n;pos++)); do
        for index in "${!todo[@]}"; do
            read_case "${todo[index]}"
            arm=${arms[(index + (order ? n-1-pos : pos)) % n]}
            tab "$phase" "$((row%jobs))" "${cpus[row%jobs]:--}" "$id" "$arm" >> "$out/order.tsv"
            ((++row))
        done
    done
}
schedule opening "${starts[@]}"
if ((probe_work)); then schedule probe "${starts[@]/#/probe-}"; fi
finals=()
for batch in "${transfers[@]}"; do
    for mode in "${modes[@]}"; do finals+=("$mode-$batch"); done
done
if [[ $control != none ]]; then finals+=(baseline); fi
schedule final "${finals[@]}"
sha256sum -- "$out/order.tsv" >> "$out/pins.sha256"

native() {
    local name=$1 code=0
    shift
    printf '%q ' PATH=/nonexistent "$@" > "$name.cmd"
    printf '\n' >> "$name.cmd"
    local TIMEFORMAT=$'%R\t%U\t%S'
    { time PATH=/nonexistent "$@" > "$name.json" 2> "$name.stderr" || code=$?; } 2> "$name.timing"
    tab "$id" "$arm" "$name" "$code" "$(< "$name.timing")" >> timing.tsv
    [[ $code == 0 || ( $name == certify && $code == 3 ) ]] || die "$id/$arm $name exited $code"
}
state_hash() {
    if [[ -e $1/discovery.bin ]]; then hash "$1/discovery.bin"; else echo -; fi
}
stage_header() {
    tab case arm parent donor lower upper version starter_lower pack_n pack_d residue work certify_work \
        improvement_work internal_verify_work replay_work peak_bytes replay_peak_bytes produce_s produce_cpu_s \
        replay_s replay_cpu_s proof_sha256 parent_sha256 donor_sha256 state_sha256 parent_state_sha256 \
        source_sha256 donor_work donor_supports donor_proposed donor_violated donor_added status restored checkpointed donor_status \
        phase state_offer batch cap origin donor_batch donor_batches donor_refits donor_paid donor_refit_work \
        donor_first_work donor_first_lower donor_last_lower
}
trial() (
    local label=$1 arm=$2 phase=$3 item solver=$binary solver_sha=$binary_sha parent=- donor=-
    local parent_sha=- donor_sha=- parent_state=- previous=0 cap=$work deadline=$seconds args=()
    for item in "${todo[@]}"; do read_case "$item"; if [[ $id == "$label" ]]; then break; fi; done
    [[ $id == "$label" ]] || die "missing case"
    mkdir -- "$base/$arm"; cd "$base/$arm"
    local offer=- batch=none origin=fresh expected=0 policy=$arm
    if [[ $arm == baseline ]]; then
        cap=$base_work deadline=$base_seconds policy=$control
        args=(--source "$base/input.pb")
        if [[ $control == early ]]; then args+=(--starter early)
        else solver=$old solver_sha=$old_sha; fi
    elif [[ $phase == opening ]]; then
        args=(--source "$base/input.pb" --starter "$arm")
        if [[ -n $starter_work ]]; then args+=(--starter-work "$starter_work"); fi
        if [[ -n $starter_seconds ]]; then args+=(--starter-seconds "$starter_seconds"); fi
    else
        policy=resume
        if [[ $phase == probe ]]; then
            cap=$probe_work deadline=$probe_seconds parent=${arm#probe-} offer=full
        else
            cap=$resume_work deadline=$resume_seconds offer=${arm%-*} batch=${arm#*-}
            read -r _ parent proposed _ < "$base/selection.tsv"
            if [[ $batch != none ]]; then donor=$proposed; fi
        fi
        sha256sum --quiet -c "$base/$parent/files.sha256"
        previous=$(fields "$base/$parent/verify.json" lower_bound)
        parent_sha=$(hash "$base/$parent/run/proof.txt")
        if [[ $offer == full ]]; then
            parent_state=$(state_hash "$base/$parent/run")
            args=(--resume "$base/$parent/run")
        else
            pin "$base/stripped/proof.txt" "$parent_sha"
            pin "$base/stripped/source.pb" "$source_sha"
            [[ ! -e $base/stripped/discovery.bin ]] || die "unexpected checkpoint"
            args=(--resume "$base/stripped")
        fi
        if [[ $donor != - ]]; then
            [[ $donor != "$parent" ]] || die "identical parent and donor arm"
            sha256sum --quiet -c "$base/$donor/files.sha256"
            donor_sha=$(hash "$base/$donor/run/proof.txt")
            pin "$base/transfer/proof.txt" "$donor_sha"
            args+=(--donor "$base/transfer" --donor-batch "$batch")
            if [[ $batch != adaptive ]]; then expected=$batch; fi
        fi
    fi
    if [[ $phase == opening && -n $reuse ]]; then
        # The immutable registry uses absolute original paths. Resolve by
        # unique suffix so an archive can be copied to another machine.
        origin=R7 solver_sha=$reuse_sha
        mkdir run
        for file in run/source.pb run/proof.txt run/discovery.bin run/RESULT.json stage.tsv; do
            suffix=/banks/$id/$arm/$file
            sha=$(awk -v s="$suffix" 'substr($0,length($0)-length(s)+1)==s {print $1; ++n} END{exit n!=1}' "$reuse/openings.sha256")
            dest=$file
            if [[ $file == stage.tsv ]]; then dest=import.tsv; fi
            cp -- "$reuse/$id/$arm/$file" "$dest"
            pin "$dest" "$sha"
        done
        cp run/RESULT.json certify.json
        # R7 signed stage rows pin the aggregate producer CPU time.
        awk -F '\t' 'BEGIN{OFS="\t"}{print $19,$20,0}' import.tsv > certify.timing
        tab "$id" "$arm" reuse - "$(< certify.timing)" >> timing.tsv
    else
        if [[ $policy != automatic ]]; then
            if [[ -n $branch ]]; then args+=(--branch-percent "$branch"); fi
            if [[ -n $bank ]]; then args+=(--branch-bank "$bank"); fi
            if ((targeted)); then args+=(--targeted); fi
        fi
        native certify "$solver" certify "${args[@]}" --out "$PWD/run" --work "$cap" --seconds "$deadline" \
            --verify-work "$internal" --memory-mib "$memory"
    fi
    # A cold verifier receives precisely the literal and the proof.
    mkdir replay
    cp -- run/{source.pb,proof.txt} replay/
    native verify "$binary" verify --certificate "$PWD/replay" --verify-work "$external" --seconds "$replay_seconds" --memory-mib "$memory"
    cmp -- replay/proof.txt run/proof.txt
    cmp -- replay/source.pb run/source.pb
    cmp -- certify.json run/RESULT.json
    cmp -- run/source.pb "$base/input.pb"
    core='verified lower_available upper_available lower_bound upper_bound gap actual_ua proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
    result=$(fields verify.json "$core")
    [[ $(fields certify.json "$core") == "$result" && $(fields verify.json status) == verified ]] || die "$id/$arm replay mismatch"
    read -r ok l u low high gap ua version src proof observed reference <<< "$result"
    [[ $ok == true && $l == true && $u == true && $src == "$source_sha" && $observed == "$obs" && $reference == "$ref" &&
       $low -ge $previous && $low -le $high && $high -eq $upper && $high -ge $target && $gap -eq high-low ]] ||
        die "$id/$arm invalid score or identity"
    pin run/proof.txt "$proof"
    if [[ $policy == resume ]]; then
        [[ $(fields certify.json prior_proof_sha256) == "$parent_sha" ]] || die "$id/$arm broken parent chain"
    elif grep -q '"prior_proof_sha256"' certify.json; then die "$id/$arm unexpected prior"; fi
    if [[ $policy != automatic ]]; then
        [[ $(fields certify.json starter_policy) == "$policy" ]] || die "$id/$arm wrong starter policy"
    fi
    if grep -q '"donor_proof_sha256"' certify.json; then
        [[ $(fields certify.json donor_proof_sha256) == "$donor_sha" ]] || die "$id/$arm wrong donor"
    fi
    row=$(fields certify.json 'work certify_work improvement_work verify_work peak_bytes')
    read -r production intake improve checked peak <<< "$row"
    row=$(fields verify.json 'verify_work peak_bytes'); read -r replay replay_peak <<< "$row"
    [[ $production -eq intake+improve && $production -le $cap && $checked -le $internal && $replay -le $external ]] ||
        die "$id/$arm work mismatch"
    starter=-
    if grep -q '"starter_lower"' certify.json; then starter=$(fields certify.json starter_lower)
    elif [[ $policy != automatic ]]; then die "$id/$arm missing starter"; fi
    awk -v name=discovery -f "$here/benchmark-banks.object.awk" certify.json > discovery.json
    row=$(fields discovery.json 'status last_pack_n last_pack_d last_residue restored checkpointed')
    read -r status num den residue restored checkpointed <<< "$row"
    [[ $status != failed && $status != rejected ]] || die "$id/$arm discovery $status"
    donor_status=-
    if [[ $policy == resume && $starter != "$previous" ]]; then die "$id/$arm wrong prior score"; fi
    if [[ $restored == true && $parent_state == - ]]; then die "restored without supplied state"; fi
    if [[ $policy != automatic ]] || grep -q '"donor_work"' discovery.json; then
        stats=$(fields discovery.json 'donor_work donor_supports donor_proposed donor_violated donor_added')
        donor_status=$(fields discovery.json donor_status)
    else stats=$(tab - - - - -); fi
    if [[ $origin == R7 || $policy == automatic ]]; then
        detail=$(tab - - - - - - - -)
    else
        detail=$(fields discovery.json 'donor_batch donor_batches donor_refits donor_paid donor_refit_work donor_first_work donor_first_lower donor_last_lower')
        if [[ $donor != - && ${detail%%$'\t'*} != "$expected" ]]; then die "$id/$arm wrong donor batch"; fi
    fi
    state=$(state_hash run)
    times=$(awk -F '\t' 'NF==3 {printf "%.3f\t%.3f%s",$1,$2+$3,(++n==2?"\n":"\t")} END{exit n!=2}' certify.timing verify.timing)
    tab "$id" "$arm" "$parent" "$donor" "$low" "$high" "$version" "$starter" "$num" "$den" "$residue" \
        "$production" "$intake" "$improve" "$checked" "$replay" "$peak" "$replay_peak" "$times" \
        "$proof" "$parent_sha" "$donor_sha" "$state" "$parent_state" "$source_sha" "$stats" "$status" "$restored" "$checkpointed" "$donor_status" \
        "$phase" "$offer" "$batch" "$cap" "$origin" "$detail" > stage.tsv
    tab "$id" tree "$arm" "$phase" "$(< discovery.json)" > discovery.raw
    printf '{"case":"%s","arm":"%s","parent":"%s","donor":"%s","parent_sha256":"%s","donor_sha256":"%s","batch":"%s","state_offer":"%s","origin":"%s","solver_sha256":"%s","verifier_sha256":"%s","work_cap":%s,"seconds":%s,"produce":%s,"verify":%s}\n' \
        "$id" "$arm" "$parent" "$donor" "$parent_sha" "$donor_sha" "$batch" "$offer" "$origin" "$solver_sha" "$binary_sha" "$cap" "$deadline" \
        "$(< certify.json)" "$(< verify.json)" > report.json
    sha256sum -- "$PWD"/run/{source.pb,proof.txt,RESULT.json} "$PWD"/{stage.tsv,verify.json,report.json,discovery.raw,timing.tsv,certify.json} > files.sha256
    if [[ $state != - ]]; then sha256sum -- "$PWD/run/discovery.bin" >> files.sha256; fi
    echo "$id $arm checked $low .. $high"
)
pool() {
    local phase=$1 slot pids=() pid bad=0
    for ((slot=0;slot<jobs && slot<12*${#todo[@]};slot++)); do
        (
            if [[ -n $cpulist ]]; then taskset -cp "${cpus[slot]}" "$BASHPID" >/dev/null; fi
            while read -r which worker cpu label arm; do
                if [[ $which == "$phase" && $worker == "$slot" ]]; then trial "$label" "$arm" "$phase"; fi
            done < "$out/order.tsv"
        ) &
        pids+=("$!")
    done
    for pid in "${pids[@]}"; do wait "$pid" || bad=1; done
    ((bad==0)) || die "$phase failed, inspect per-trial logs"
}
stage_header > "$out/stages.tsv"
collect() {
    local section=$1 phase worker cpu id arm folder
    while read -r phase worker cpu id arm; do
        [[ $phase == "$section" ]] || continue
        folder=$out/$id/$arm
        sha256sum --quiet -c "$folder/files.sha256"
        cat "$folder/files.sha256" >> "$out/$section.sha256"
        cat "$folder/stage.tsv" >> "$out/stages.tsv"
        cat "$folder/timing.tsv" >> "$out/timing.tsv"
        cat "$folder/discovery.raw" >> "$out/discovery.raw"
        cat "$folder/report.json" >> "$out/reports.jsonl"
    done < "$out/order.tsv"
    sha256sum -- "$out/$section.sha256" >> "$out/pins.sha256"
}
tab case arm phase exit wall_s user_s system_s > "$out/timing.tsv"
pool opening
collect opening
if ((probe_work)); then pool probe; collect probe; fi
tab case recipient donor best_owner best_lower recipient_gain recipient_work recipient_pack_n recipient_pack_d \
    donor_lower donor_gain donor_work donor_pack_n donor_pack_d recipient_sha256 donor_sha256 distinct_proofs > "$out/selection.tsv"
tab case starter eligible start_lower opening_lower endpoint gain cumulative_work pack_n pack_d selected offered > "$out/signals.tsv"
for item in "${todo[@]}"; do
    read_case "$item"
    awk -F '\t' -v c="$id" 'NR==1 || $1==c' "$out/stages.tsv" > "$base/prefix.tsv"
    awk -v probe="$probe_work" -v signals="$out/signals.tsv" -f "$here/benchmark-adaptive.pick.awk" "$base/prefix.tsv" > "$base/selection.tsv"
    cat "$base/selection.tsv" >> "$out/selection.tsv"
    read -r _ parent donor _ < "$base/selection.tsv"
    mkdir "$base/stripped" "$base/transfer"
    cp -- "$base/$parent/run"/{source.pb,proof.txt} "$base/stripped/"
    cp -- "$base/$donor/run/proof.txt" "$base/transfer/"
    sha256sum -- "$base"/{selection,prefix}.tsv "$base"/stripped/{source.pb,proof.txt} "$base/transfer/proof.txt" >> "$out/pins.sha256"
done
sha256sum -- "$out"/{selection,signals}.tsv >> "$out/pins.sha256"
check_prefix() {
    sha256sum --quiet -c "$out/pins.sha256" "$out/opening.sha256"
    if ((probe_work)); then sha256sum --quiet -c "$out/probe.sha256"; fi
}
check_prefix
pool final
collect final
check_prefix
awk -f "$here/benchmark-certify-discovery.awk" "$out/discovery.raw" > "$out/discovery.tsv"
awk -v control="$control" -v work="$work" -v probe="$probe_work" -v resume="$resume_work" -v base="$base_work" \
    -v states="$states" -v batches="$batches" -v comparison="$out/comparison.tsv" \
    -f "$here/benchmark-adaptive.summary.awk" "$out/plan.tsv" "$out/selection.tsv" "$out/stages.tsv" > "$out/results.tsv"
sha256sum -- "$out"/{results.tsv,comparison.tsv,reports.jsonl,discovery.tsv,timing.tsv,stages.tsv,pins.sha256} > "$out/outputs.sha256"
cat "$out/comparison.tsv"
