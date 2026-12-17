#!/usr/bin/env bash
# Research-side fixed-input campaigns. Archived owner evidence is only
# opened for audit. The sole opening input to each solver is a new copy of
# the selected tree. Later passes can see only their own preceding output.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
    cat <<'HELP'
publication/benchmark-certify.sh --binary FILE --r5 DIR --out NEW_DIR [options]

  --cases d1,d3,d4,d7,d10          Default shown. Select any d1 through d10.
  --source tree|founder|both       Default tree, the R5 checked literal.
  --baseline FILE                  Also run this binary at the same outer caps.
  --passes N                       Resumptions following the cold run, default 1.
  --jobs N                         Concurrent cases, default 1.
  --work N --seconds N             Initial call, default 96000000000 and 300.
  --starter-work N                 Optional, candidate initial call only.
  --starter-seconds N              Optional, candidate initial call only.
  --branch-percent N               Candidate only, all passes, 0 to 100.
  --resume-work N --resume-seconds N   Per restart, inherit initial caps.
  --verify-work N --memory-mib N   Each call, defaults 120000000000 and 4096.
  --replay-work N --replay-seconds N   Independent checks, defaults 120000000000 and 600.

The checker is --binary for all arms. Verified misses are reported, not
treated as process failures. An incomplete chain fails the campaign.
HELP
}
die() { echo "benchmark-certify: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "file changed or missing at $1"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
executable() { [[ -x $1 && -f $1 ]] || die "expected executable $1"; realpath -e -- "$1"; }
binary= baseline= r5= out= cases=d1,d3,d4,d7,d10 source_mode=tree jobs=1 passes=1
work=96000000000 seconds=300 resume_work= resume_seconds= start_work= start_seconds= branch=
verify_work=120000000000 memory=4096 replay_work=120000000000 replay_seconds=600
while (($#)); do
    case "$1" in -h|--help) usage; exit 0 ;; esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(executable "$2") ;;
        --baseline) baseline=$(executable "$2") ;;
        --r5) r5=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --cases) cases=$2 ;;
        --source) source_mode=$2 ;;
        --branch-percent)
            [[ $2 =~ ^(0|[1-9][0-9]?|100)$ ]] || die "expected a branch percentage from 0 to 100"
            branch=$2 ;;
        --work|--seconds|--starter-work|--starter-seconds|--resume-work|--resume-seconds|--verify-work|--memory-mib|--replay-work|--replay-seconds|--jobs|--passes)
            [[ $2 =~ ^[1-9][0-9]{0,14}$ || ( $1 == --passes && $2 == 0 ) ]] || die "invalid $1"
            case "$1" in
                --work) work=$2 ;;
                --seconds) seconds=$2 ;;
                --starter-work) start_work=$2 ;;
                --starter-seconds) start_seconds=$2 ;;
                --resume-work) resume_work=$2 ;;
                --resume-seconds) resume_seconds=$2 ;;
                --verify-work) verify_work=$2 ;;
                --memory-mib) memory=$2 ;;
                --replay-work) replay_work=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
                --jobs) jobs=$2 ;;
                --passes) passes=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
case "$source_mode" in
    tree|founder) sources=("$source_mode") ;;
    both) sources=(tree founder) ;;
    *) die "expected --source tree, founder or both" ;;
esac
[[ -n $binary && -d $r5 && -n $out ]] || die "supply --binary, --r5 and --out"
((${start_work:-0}<=work && ${start_seconds:-0}<=seconds*2/3)) ||
    die "starter caps must fit initial work and two thirds of initial time"
resume_work=${resume_work:-$work} resume_seconds=${resume_seconds:-$seconds}
arms=(candidate)
candidate_sha=$(hash "$binary")
baseline_sha=-
if [[ -n $baseline ]]; then arms+=(baseline); baseline_sha=$(hash "$baseline"); fi
verify=(--verify-work "$replay_work" --seconds "$replay_seconds" --memory-mib "$memory")
targets=$here/../docs/atg/horizons_intervals.tsv
founders=$here/benchmark-founders.tsv
checked=$r5/release-founders/verified.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
pin "$founders" 94af0ffc5179fea778eb1b77106ccf4852cc9860c1c65887f7f54899e430bf3b
pin "$checked" d0b8dcf19d0e1efa3a77fbfd188ec3e1fd9d1bce6a78bc9824790401e586af5f
pin "$r5/R5.tsv" 9782db8a6056dec0f0f26a60d295bc1ffb8f5a9b9b130820019253221cf130ee
pin "$r5/SHA256SUMS" cd0024e95126e97f28747a9d459f7a166cd26ae062e76e97bd5bd239583fac3c
mkdir -- "$out" || die "output directory must be new"
awk -v cases="$cases" -f "$here/benchmark-certify-plan.awk" "$targets" "$founders" "$checked" \
    "$r5/SHA256SUMS" "$r5/R5.tsv" > "$out/plan.tsv"
mapfile -t todo < <(tail -n +2 "$out/plan.tsv")
tab candidate_sha256 baseline_sha256 source passes jobs work seconds starter_work starter_seconds \
    resume_work resume_seconds verify_work memory_mib replay_work replay_seconds branch_percent > "$out/limits.tsv"
tab "$candidate_sha" "$baseline_sha" "$source_mode" "$passes" "$jobs" "$work" "$seconds" \
    "${start_work:--}" "${start_seconds:--}" "$resume_work" "$resume_seconds" "$verify_work" "$memory" \
    "$replay_work" "$replay_seconds" "${branch:--}" >> "$out/limits.tsv"
sha256sum -- "$binary" "$here"/benchmark-certify{.sh,-starter.sh,-*.awk} "$here/bench-json.awk" "$targets" \
    "$founders" "$checked" "$r5/R5.tsv" "$r5/SHA256SUMS" "$out"/{plan,limits}.tsv > "$out/pins.sha256"
if [[ -n $baseline ]]; then sha256sum -- "$baseline" >> "$out/pins.sha256"; fi

native() {
    local phase=$1 code=0
    shift
    printf '%q ' PATH=/nonexistent "$@" > "$phase.cmd"
    printf '\n' >> "$phase.cmd"
    local TIMEFORMAT=$'%R\t%U\t%S'
    { time PATH=/nonexistent "$@" > "$phase.json" 2> "$phase.stderr" || code=$?; } 2> "$phase.timing"
    tab "$id" "$kind" "$arm" "$pass" "$phase" "$code" "$(< "$phase.timing")" >> "$base/timing.tsv"
    [[ $code == 0 || ( $phase == certify && $code == 3 ) ]] ||
        die "$id $kind $arm pass $pass $phase failed ($code), see $PWD/$phase.stderr"
}

# Cold starts must be reproducible without opening the historical proof
# archive in the solver. Replay the distinct R5 owners once per case.
audit() {
    local kind=audit arm=- pass=- row proofdir
    mkdir "$base/audit"; cd "$base/audit"
    pin "$run/source.pb" "$founder_sha"; pin "$run/witness.pb" "$tree_sha"
    # An equal endpoint alone does not establish founder-only provenance.
    # Bind the cold command and its reports to the archived release manifest.
    awk -v owner="./$tree_owner" '
        $2==owner "/solve.cmd" || $2==owner "/run/RESULT.json" || $2==owner "/run/RUN.json" {print; n++}
        END {exit n!=3}
    ' "$r5/SHA256SUMS" > archive.sha256
    (cd "$r5"; sha256sum --quiet -c "$base/audit/archive.sha256")
    [[ $(fields "$run/RUN.json" prior) == false && -s $r5/$tree_owner/solve.cmd ]] || die "$id prior solution"
    if grep -Eq '(^|[[:space:]])--(prior|donor|plan)([[:space:]=]|$)' "$r5/$tree_owner/solve.cmd"; then
        die "$id archived solver used external hints"
    fi
    native solution "$binary" verify --solution "$run" "${verify[@]}"
    row=$(fields solution.json 'verified lower_bound upper_bound witness_total source_sha256 witness_sha256 observations_sha256 reference_sha256 proof_sha256')
    [[ $row == "$(tab true "$solution_l" "$r5_u" "$r5_u" "$founder_sha" "$tree_sha" "$obs" "$ref" "$solution_sha")" ]] ||
        die "$id R5 tree or solution changed"
    if [[ $tree_owner == "$proof_owner" ]]; then
        [[ $solution_l == "$r5_l" && $solution_sha == "$r5_sha" ]] || die "$id R5 proof owner mismatch"
    else
        proofdir=$r5/$proof_owner
        if [[ -d $proofdir/run ]]; then proofdir=$proofdir/run; fi
        pin "$proofdir/proof.txt" "$r5_sha"; pin "$proofdir/source.pb" "$proof_src"
        native lower "$binary" verify --certificate "$proofdir" "${verify[@]}"
        row=$(fields lower.json 'status verified lower_bound upper_bound observations_sha256 reference_sha256 source_sha256 proof_sha256')
        [[ $row == "$(tab verified true "$r5_l" "$r5_u" "$obs" "$ref" "$proof_src" "$r5_sha")" ]] ||
            die "$id R5 lower owner changed"
    fi
    sha256sum -- "$run"/{source.pb,witness.pb,RESULT.json,RUN.json} "$r5/$tree_owner/solve.cmd" > "$base/inputs.sha256"
    if [[ $tree_owner != "$proof_owner" ]]; then
        sha256sum -- "$proofdir"/{proof.txt,source.pb} >> "$base/inputs.sha256"
    fi
}

# State files are optional search hints. They can never authorize a floor.
state_hash() {
    if [[ -e $1/discovery.bin ]]; then
        [[ -f $1/discovery.bin && ! -L $1/discovery.bin ]] || die "invalid state at $1"
        hash "$1/discovery.bin"
    else printf '%s\n' -; fi
}

chain() {
    local arm=$1 solver=$binary solver_sha=$candidate_sha pass parent=- parent_sha=- prior_state=-
    local cap sec starter_w starter_s reserve step expected actual state cost details row start extra elapsed
    local low high ua version proof gap optimal producer internal peak replay replay_peak
    local previous_l=0 previous_u=$input_score
    local args=()
    if [[ $arm == baseline ]]; then solver=$baseline solver_sha=$baseline_sha; fi
    for ((pass=0; pass<=passes; ++pass)); do
        step=$id/$kind/$arm/pass-$pass
        mkdir -p -- "$out/$step"; cd "$out/$step"
        starter_w=0 starter_s=0
        if ((pass==0)); then
            cap=$work sec=$seconds
            args=(--source "$source_file")
            if [[ $arm == candidate ]]; then
                if [[ -n $start_work ]]; then args+=(--starter-work "$start_work"); starter_w=$start_work; fi
                if [[ -n $start_seconds ]]; then args+=(--starter-seconds "$start_seconds"); starter_s=$start_seconds; fi
            fi
        else
            cap=$resume_work sec=$resume_seconds
            pin "$parent/proof.txt" "$parent_sha"
            [[ $(state_hash "$parent") == "$prior_state" ]] || die "$step parent state changed"
            args=(--resume "$parent")
        fi
        reserve=null
        if [[ $arm == candidate && -n $branch ]]; then
            args+=(--branch-percent "$branch")
            reserve=$branch
        fi
        native certify "$solver" certify "${args[@]}" --out "$PWD/run" --seconds "$sec" \
            --work "$cap" --verify-work "$verify_work" --memory-mib "$memory"
        native verify "$binary" verify --certificate "$PWD/run" "${verify[@]}"
        cmp -- certify.json run/RESULT.json
        cmp -- "$source_file" run/source.pb
        expected=$(fields certify.json "$core")
        actual=$(fields verify.json "$core")
        [[ $actual == "$expected" && $(fields verify.json status) == verified ]] || die "$step replay mismatch"
        read -r ok has_l has_u low high gap optimal ua version proof raw observed reference <<< "$actual"
        [[ $ok == true && $has_l == true && $has_u == true && $observed == "$obs" && $reference == "$ref" &&
           $raw == "$source_sha" ]] || die "$step wrong identity"
        pin run/proof.txt "$proof"; pin run/source.pb "$source_sha"
        [[ $low -ge $previous_l && $high -le $previous_u && $high -ge $low && $gap -eq high-low &&
           $high -ge $target_l && $low -le $target_u ]] || die "$step regressed or inconsistent interval"
        [[ ( $gap == 0 && $optimal == true ) || ( $gap != 0 && $optimal == false ) ]] || die "$step invalid closure"
        if ((pass)); then
            [[ $(fields certify.json prior_proof_sha256) == "$parent_sha" ]] || die "$step broken lineage"
            [[ $(state_hash "$parent") == "$prior_state" ]] || die "$step parent state changed"
        elif grep -q '"prior_proof_sha256"' certify.json; then die "$step unexpected prior"; fi
        row=$(fields certify.json 'work certify_work improvement_work verify_work peak_bytes elapsed_ns')
        read -r producer start extra internal peak elapsed <<< "$row"
        row=$(fields verify.json 'verify_work peak_bytes'); read -r replay replay_peak <<< "$row"
        [[ $producer -eq start+extra && $producer -le $cap && $internal -le $verify_work && $replay -le $replay_work ]] ||
            die "$step inconsistent work"
        state=$(state_hash run)
        sha256sum -- "$PWD"/run/{source.pb,proof.txt,RESULT.json} >> "$base/inputs.sha256"
        if [[ $state != - ]]; then sha256sum -- "$PWD/run/discovery.bin" >> "$base/inputs.sha256"; fi
        # The complete native JSON records include new discovery counters
        # automatically. Never promote discovery metadata to evidence.
        printf '{"case":"%s","source":"%s","arm":"%s","pass":%s,"directory":"%s","producer_sha256":"%s","checker_sha256":"%s","r5_owner":"%s","r5_lower":%s,"r5_upper":%s,"target_lower":%s,"target_upper":%s,"work_limit":%s,"seconds":%s,"starter_work":%s,"starter_seconds":%s,"branch_percent":%s,"verify_work_limit":%s,"replay_work_limit":%s,"replay_seconds":%s,"memory_mib":%s,"prior_state":"%s","state":"%s","produce":%s,"verify":%s}\n' \
            "$id" "$kind" "$arm" "$pass" "$step" "$solver_sha" "$candidate_sha" "$tree_owner" "$r5_l" "$r5_u" "$target_l" "$target_u" \
            "$cap" "$sec" "$starter_w" "$starter_s" "$reserve" "$verify_work" "$replay_work" "$replay_seconds" "$memory" "$prior_state" "$state" \
            "$(< certify.json)" "$(< verify.json)" >> "$base/reports.jsonl"
        details=$(sed -n 's/^.*"discovery":[[:space:]]*\({.*}\)}[[:space:]]*$/\1/p' certify.json)
        [[ -n $details ]] || die "$step missing search diagnostics"
        tab "$id" "$kind" "$arm" "$pass" "$details" >> "$base/discovery.raw"
        row=$(fields - status <<< "$details")
        [[ $row != failed && $row != rejected ]] || die "$step discovery $row despite successful proof replay"
        cost=$(awk -F '\t' 'NF==3 {printf "%.3f\t%.3f%s",$1,$2+$3,(++n==2?"\n":"\t")} END{exit n!=2}' certify.timing verify.timing)
        tab "$id" "$kind" "$arm" "$pass" "$low" "$high" "$ua" "$gap" "$version" "$((low-r5_l))" "$((low-target_l))" \
            "$((high-r5_u))" "$((high-target_u))" "$producer" "$start" "$extra" "$internal" "$replay" "$peak" "$replay_peak" \
            "$elapsed" "$cost" "$source_sha" "$proof" "$parent_sha" "$state" "$prior_state" "$step" >> "$base/stages.tsv"
        parent=$PWD/run parent_sha=$proof prior_state=$state previous_l=$low previous_u=$high
        if ((gap==0)); then break; fi
    done
}

core='verified lower_available upper_available lower_bound upper_bound gap globally_optimal actual_ua proof_version proof_sha256 source_sha256 observations_sha256 reference_sha256'
read_case() {
    IFS=$'\t' read -r id target_l target_u r5_l r5_u initial proof_owner tree_owner r5_sha founder_sha \
        tree_sha obs ref solution_l solution_sha proof_src <<< "$1"
    base=$out/$id run=$r5/$tree_owner/run
}
run_case() {
    read_case "$1"
    mkdir -- "$base"
    audit
    for kind in "${sources[@]}"; do
        mkdir "$base/$kind"
        source_file=$base/$kind/input.pb
        if [[ $kind == tree ]]; then
            cp -- "$run/witness.pb" "$source_file"
            source_sha=$tree_sha input_score=$r5_u
        else
            cp -- "$run/source.pb" "$source_file"
            source_sha=$founder_sha input_score=$initial
        fi
        pin "$source_file" "$source_sha"
        sha256sum -- "$source_file" >> "$base/inputs.sha256"
        for arm in "${arms[@]}"; do chain "$arm"; done
    done
    sha256sum --quiet -c "$base/inputs.sha256"
    touch "$base/complete"
    echo "$id checked ${#sources[@]} source(s), ${#arms[@]} arm(s)"
}
bad=0 active=0
for item in "${todo[@]}"; do
    ( run_case "$item" ) &
    ((++active))
    if ((active>=jobs)); then wait -n || bad=1; active=$((active-1)); fi
done
while ((active)); do wait -n || bad=1; active=$((active-1)); done
tab case source arm pass lower upper upper_UA gap version lower_vs_r5 lower_vs_history upper_vs_r5 upper_vs_history work \
    certify_work improvement_work internal_verify_work replay_work peak_bytes replay_peak_bytes elapsed_ns \
    produce_s produce_cpu_s replay_s replay_cpu_s source_sha256 proof_sha256 prior_proof_sha256 state_sha256 prior_state_sha256 directory > "$out/stages.tsv"
tab case source arm pass phase exit wall_s user_s system_s > "$out/timing.tsv"
for item in "${todo[@]}"; do
    read_case "$item"
    for file in stages.tsv timing.tsv reports.jsonl discovery.raw; do
        if [[ -s $base/$file ]]; then cat "$base/$file" >> "$out/$file"; fi
    done
    if [[ ! -f $base/complete ]]; then echo "FAILED $id" >&2; bad=1; fi
done
sha256sum --quiet -c "$out/pins.sha256" || bad=1
((bad==0)) || die "incomplete comparison, see per-case logs"
awk -f "$here/benchmark-certify-discovery.awk" "$out/discovery.raw" > "$out/discovery.tsv"
awk -v sources="$source_mode" -v arms="${#arms[@]}" -v passes="$passes" -v comparison="$out/comparison.tsv" \
    -f "$here/benchmark-certify-summary.awk" "$out/plan.tsv" "$out/stages.tsv" > "$out/results.tsv"
"$here/benchmark-certify-starter.sh" "$out" > "$out/starter.tsv"
cat "$out/comparison.tsv"
