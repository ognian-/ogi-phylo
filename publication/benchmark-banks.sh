#!/usr/bin/env bash
# Research-side comparison on the same literal tree and opening portfolio.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-banks.sh --binary FILE --r6 DIR --out NEW_DIR [options]

  --baseline FILE                Additional single opening and continuation.
  --cases d1,d3,d4               Default shown, subsets allowed.
  --work N --seconds N           Each opening, defaults 24000000000 and 120.
  --resume-work N --resume-seconds N    Each continuation, 48000000000 and 180.
  --starter-work N --starter-seconds N  Candidate openings only, native defaults.
  --branch-percent 0..99         Candidate calls only, leave room for donor.
  --targeted | --attribute       Optional native candidate controls.
  --branch-bank full|compact     Optional candidate policy, native default.
  --verify-work N --memory-mib N Each native producer, 120000000000 and 4096.
  --replay-work N --replay-seconds N    External checker, 120000000000 and 600.
  --order 0|1                    Reverse the rotation and paired order with 1.
  --jobs N                       Concurrent calls, default 1 or CPU list size.
  --cpus 0,2,4                   Pin one worker per distinct CPU using taskset.
HELP
}
die() { echo "benchmark-banks: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "changed or missing file $1"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
executable() { [[ -x $1 && -f $1 ]] || die "expected executable $1"; realpath -e -- "$1"; }
binary= old= r6= out= cases=d1,d3,d4 order=0 jobs= cpulist= cpus=()
work=24000000000 seconds=120 resume_work=48000000000 resume_seconds=180
starter_work= starter_seconds= branch= bank= targeted=0 attribute=0 internal=120000000000 memory=4096
external=120000000000 replay_seconds=600
while (($#)); do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --targeted) targeted=1; shift; continue ;;
        --attribute) attribute=1; shift; continue ;;
    esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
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
        --jobs|--work|--seconds|--starter-work|--starter-seconds|--resume-work|--resume-seconds|--verify-work|--memory-mib|--replay-work|--replay-seconds)
            [[ $2 =~ ^[1-9][0-9]{0,14}$ ]] || die "invalid $1"
            case "$1" in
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
[[ -z $bank || ( $branch != 0 && $attribute == 0 ) ]] || die "branch policy incompatible with attribution or zero share"
[[ $attribute == 0 || ${branch:-0} == 0 ]] || die "attribution incompatible with positive branch share"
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
tab binary_sha256 baseline_sha256 jobs cpus order work seconds starter_work starter_seconds resume_work \
    resume_seconds branch_percent verify_work replay_work replay_seconds memory_mib targeted attribute branch_bank > "$out/limits.tsv"
tab "$binary_sha" "$old_sha" "$jobs" "${cpulist:--}" "$order" "$work" "$seconds" "${starter_work:--}" \
    "${starter_seconds:--}" "$resume_work" "$resume_seconds" "${branch:--}" "$internal" "$external" "$replay_seconds" "$memory" "$targeted" "$attribute" "${bank:--}" >> "$out/limits.tsv"
sha256sum -- "$binary" "$here"/benchmark-banks.{sh,*.awk} "$here"/{bench-json,benchmark-certify-discovery}.awk \
    "$targets" "$r6/portfolio.tsv" "$r6/all-scores.tsv" "$out"/{plan,limits}.tsv > "$out/pins.sha256"
if [[ -n $old ]]; then sha256sum -- "$old" >> "$out/pins.sha256"; fi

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
if [[ -n $old ]]; then starts+=(old); fi
tab phase worker cpu case arm > "$out/order.tsv"
schedule() {
    local phase=$1 index pos arm row=0 n=${#starts[@]}
    if [[ $phase == continuation ]]; then n=2; if [[ -n $old ]]; then n=3; fi; fi
    for ((pos=0;pos<n;pos++)); do
        for index in "${!todo[@]}"; do
            read_case "${todo[index]}"
            if [[ $phase == opening ]]; then
                arm=${starts[(index + (order ? n-1-pos : pos)) % n]}
            elif ((pos==2)); then arm=baseline
            elif (((index+order+pos)%2)); then arm=exchange
            else arm=independent; fi
            tab "$phase" "$((row%jobs))" "${cpus[row%jobs]:--}" "$id" "$arm" >> "$out/order.tsv"
            ((++row))
        done
    done
}
schedule opening; schedule continuation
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
        source_sha256 donor_work donor_supports donor_proposed donor_violated donor_added status restored checkpointed donor_status
}
trial() (
    local label=$1 arm=$2 phase=$3 item solver=$binary solver_sha=$binary_sha parent=- donor=-
    local parent_sha=- donor_sha=- parent_state=- previous=0 cap=$work deadline=$seconds args=()
    for item in "${todo[@]}"; do read_case "$item"; if [[ $id == "$label" ]]; then break; fi; done
    [[ $id == "$label" ]] || die "missing case"
    mkdir -- "$base/$arm"; cd "$base/$arm"
    if [[ $arm == old || $arm == baseline ]]; then solver=$old solver_sha=$old_sha; fi
    if [[ $phase == opening ]]; then
        args=(--source "$base/input.pb")
        if [[ $arm != old ]]; then
            args+=(--starter "$arm")
            if [[ -n $starter_work ]]; then args+=(--starter-work "$starter_work"); fi
            if [[ -n $starter_seconds ]]; then args+=(--starter-seconds "$starter_seconds"); fi
        fi
    else
        cap=$resume_work deadline=$resume_seconds
        read -r _ parent offered _ < "$base/selection.tsv"
        if [[ $arm == baseline ]]; then parent=old; fi
        sha256sum --quiet -c "$base/$parent/files.sha256"
        parent_sha=$(hash "$base/$parent/run/proof.txt")
        parent_state=$(state_hash "$base/$parent/run")
        previous=$(fields "$base/$parent/verify.json" lower_bound)
        args=(--resume "$base/$parent/run")
        if [[ $arm == exchange ]]; then
            donor=$offered
            [[ $donor != "$parent" ]] || die "identical parent and donor arm"
            sha256sum --quiet -c "$base/$donor/files.sha256"
            donor_sha=$(hash "$base/$donor/run/proof.txt")
            args+=(--donor "$base/$donor/run")
        fi
    fi
    if [[ $arm != old && $arm != baseline ]]; then
        if [[ -n $branch ]]; then args+=(--branch-percent "$branch"); fi
        if [[ -n $bank ]]; then args+=(--branch-bank "$bank"); fi
        if ((targeted)); then args+=(--targeted); fi
        if ((attribute)); then args+=(--attribute); fi
    fi
    native certify "$solver" certify "${args[@]}" --out "$PWD/run" --work "$cap" --seconds "$deadline" \
        --verify-work "$internal" --memory-mib "$memory"
    native verify "$binary" verify --certificate "$PWD/run" --verify-work "$external" --seconds "$replay_seconds" --memory-mib "$memory"
    cmp -- certify.json run/RESULT.json
    cmp -- run/source.pb "$base/input.pb"
    core='verified lower_available upper_available lower_bound upper_bound gap actual_ua proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
    result=$(fields verify.json "$core")
    [[ $(fields certify.json "$core") == "$result" && $(fields verify.json status) == verified ]] || die "$id/$arm replay mismatch"
    read -r ok l u low high gap ua version src proof observed reference <<< "$result"
    [[ $ok == true && $l == true && $u == true && $src == "$source_sha" && $observed == "$obs" && $reference == "$ref" &&
       $low -ge $previous && $low -le $high && $high -le $upper && $high -ge $target && $gap -eq high-low ]] ||
        die "$id/$arm invalid score or identity"
    pin run/proof.txt "$proof"
    if [[ $phase == continuation ]]; then
        [[ $(fields certify.json prior_proof_sha256) == "$parent_sha" ]] || die "$id/$arm broken parent chain"
    elif grep -q '"prior_proof_sha256"' certify.json; then die "$id/$arm unexpected prior"; fi
    if [[ $arm != old && $arm != baseline ]]; then
        policy=$arm
        if [[ $phase == continuation ]]; then policy=resume; fi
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
    elif [[ $arm != old && $arm != baseline ]]; then die "$id/$arm missing starter"; fi
    awk -v name=discovery -f "$here/benchmark-banks.object.awk" certify.json > discovery.json
    row=$(fields discovery.json 'status last_pack_n last_pack_d last_residue restored checkpointed')
    read -r status num den residue restored checkpointed <<< "$row"
    [[ $status != failed && $status != rejected ]] || die "$id/$arm discovery $status"
    donor_status=-
    if [[ $arm != old && $arm != baseline ]] || grep -q '"donor_work"' discovery.json; then
        stats=$(fields discovery.json 'donor_work donor_supports donor_proposed donor_violated donor_added')
        donor_status=$(fields discovery.json donor_status)
    else stats=$(tab - - - - -); fi
    state=$(state_hash run)
    times=$(awk -F '\t' 'NF==3 {printf "%.3f\t%.3f%s",$1,$2+$3,(++n==2?"\n":"\t")} END{exit n!=2}' certify.timing verify.timing)
    tab "$id" "$arm" "$parent" "$donor" "$low" "$high" "$version" "$starter" "$num" "$den" "$residue" \
        "$production" "$intake" "$improve" "$checked" "$replay" "$peak" "$replay_peak" "$times" \
        "$proof" "$parent_sha" "$donor_sha" "$state" "$parent_state" "$source_sha" "$stats" "$status" "$restored" "$checkpointed" "$donor_status" > stage.tsv
    tab "$id" tree "$arm" "$phase" "$(< discovery.json)" > discovery.raw
    printf '{"case":"%s","arm":"%s","parent":"%s","donor":"%s","parent_sha256":"%s","donor_sha256":"%s","solver_sha256":"%s","verifier_sha256":"%s","work_cap":%s,"seconds":%s,"produce":%s,"verify":%s}\n' \
        "$id" "$arm" "$parent" "$donor" "$parent_sha" "$donor_sha" "$solver_sha" "$binary_sha" "$cap" "$deadline" \
        "$(< certify.json)" "$(< verify.json)" > report.json
    sha256sum -- "$PWD"/run/{source.pb,proof.txt,RESULT.json} "$PWD"/{stage.tsv,verify.json,report.json} > files.sha256
    if [[ $state != - ]]; then sha256sum -- "$PWD/run/discovery.bin" >> files.sha256; fi
    echo "$id $arm checked $low .. $high"
)
pool() {
    local phase=$1 slot pids=() pid bad=0
    for ((slot=0;slot<jobs && slot<4*${#todo[@]};slot++)); do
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

pool opening
stage_header > "$out/stages.tsv"
tab case recipient donor best_owner best_lower pack_n pack_d gain discovery_work donor_lower donor_pack_n \
    donor_pack_d donor_gain donor_discovery_work recipient_sha256 donor_sha256 distinct_proofs > "$out/selection.tsv"
for item in "${todo[@]}"; do
    read_case "$item"
    stage_header > "$base/openings.tsv"
    for arm in "${starts[@]}"; do
        cat "$base/$arm/stage.tsv" >> "$base/openings.tsv"
        cat "$base/$arm/stage.tsv" >> "$out/stages.tsv"
        cat "$base/$arm/files.sha256" >> "$out/openings.sha256"
    done
    awk -f "$here/benchmark-banks.pick.awk" "$base/openings.tsv" > "$base/selection.tsv"
    cat "$base/selection.tsv" >> "$out/selection.tsv"
    sha256sum -- "$base"/{openings,selection}.tsv >> "$out/openings.sha256"
done
sha256sum -- "$out/selection.tsv" "$out/openings.sha256" >> "$out/pins.sha256"
sha256sum --quiet -c "$out/pins.sha256" "$out/openings.sha256"
pool continuation
tab case arm phase exit wall_s user_s system_s > "$out/timing.tsv"
while read -r phase worker cpu id arm; do
    [[ $phase != phase ]] || continue
    base=$out/$id/$arm
    sha256sum --quiet -c "$base/files.sha256"
    if [[ $phase == continuation ]]; then cat "$base/stage.tsv" >> "$out/stages.tsv"; fi
    cat "$base/timing.tsv" >> "$out/timing.tsv"
    cat "$base/discovery.raw" >> "$out/discovery.raw"
    cat "$base/report.json" >> "$out/reports.jsonl"
done < "$out/order.tsv"
sha256sum --quiet -c "$out/pins.sha256" "$out/openings.sha256"
awk -f "$here/benchmark-certify-discovery.awk" "$out/discovery.raw" > "$out/discovery.tsv"
awk -v baseline="$old_sha" -v work="$work" -v resume="$resume_work" -v comparison="$out/comparison.tsv" \
    -f "$here/benchmark-banks.summary.awk" "$out/plan.tsv" "$out/selection.tsv" "$out/stages.tsv" > "$out/results.tsv"
cat "$out/comparison.tsv"
