#!/usr/bin/env bash
# Continue independently checked fresh founders. This harness stays outside the release.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
die() { echo "benchmark-resume: $*" >&2; exit 1; }
usage() {
    cat <<'HELP'
publication/benchmark-resume.sh --binary FILE --suite BENCHMARK_DIR [--suite ...] --out NEW_DIR

  --cases d1,d5,Startmat           Default all fresh cases in the supplied suites
  --passes N                       Maximum per fresh trial, default 1, 0 to audit
  --jobs N                         Concurrent chains, default 1
  --work N --verify-work N         Per pass, defaults 96000000000 and 120000000000
  --seconds N --memory-mib N       Per pass, defaults 230 and 4096
  --replay-seconds N --replay-work N   Per external check, defaults 600 and 120000000000
  --require-frontier               Fail unless every selected case meets both targets

Each suite must be a complete checked benchmark.sh output with fresh trials.
Repeated cases across suites are independent chains. Results preserve literal
and proof owners even if their best scores come from different chains.
HELP
}
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "hash mismatch at $1"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
one() { awk -F '\t' -v id="$2" '$1==id{print; n++} END{if(n!=1)exit 1}' "$1"; }
out= binary= cases= passes=1 jobs=1 seconds=230 memory=4096 strict=0
work=96000000000 internal=120000000000 replay_seconds=600 external=120000000000
suites=()
while (($#)); do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --require-frontier) strict=1; shift; continue ;;
    esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$2 ;;
        --out) out=$2 ;;
        --suite)
            [[ -d $2 ]] || die "missing suite $2"
            dir=$(realpath -e -- "$2")
            for old in "${suites[@]}"; do [[ $old != "$dir" ]] || die "duplicate suite"; done
            suites+=("$dir") ;;
        --cases) cases=${2//startmat/Startmat} ;;
        --passes|--jobs|--work|--verify-work|--seconds|--memory-mib|--replay-seconds|--replay-work)
            [[ $2 =~ ^[1-9][0-9]{0,17}$ || ( $1 == --passes && $2 == 0 ) ]] || die "invalid $1"
            case "$1" in
                --passes) passes=$2 ;;
                --jobs) jobs=$2 ;;
                --work) work=$2 ;;
                --verify-work) internal=$2 ;;
                --seconds) seconds=$2 ;;
                --memory-mib) memory=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
                --replay-work) external=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -x $binary && -f $binary && -n $out && ${#suites[@]} -gt 0 ]] || die "supply --binary, --suite and --out"
binary=$(realpath -e -- "$binary")
out=$(realpath -m -- "$out")
mkdir -- "$out" || die "output directory must be new"
targets=$here/../docs/atg/horizons_intervals.tsv
founders=$here/benchmark-founders.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
pin "$founders" 94af0ffc5179fea778eb1b77106ccf4852cc9860c1c65887f7f54899e430bf3b
sha256sum -- "$binary" "$targets" "$founders" "$here"/benchmark-resume{.sh,-*.awk} \
    "$here"/bench-{json,gates}.awk "$here/benchmark-metrics.sh" > "$out/pins.sha256"
tab suite path > "$out/suites.tsv"
tab passes work verify_work seconds memory_mib replay_work replay_seconds jobs strict > "$out/limits.tsv"
tab "$passes" "$work" "$internal" "$seconds" "$memory" "$external" "$replay_seconds" "$jobs" "$strict" >> "$out/limits.tsv"
tab chain suite trial case founder_sha256 initial target_lower target_upper observations_sha256 reference_sha256 > "$out/plan.tsv"
for i in "${!suites[@]}"; do
    suite=${suites[i]}
    [[ $suite != *$'\t'* && $suite != *$'\n'* ]] || die "invalid suite path"
    tab "$i" "$suite" >> "$out/suites.tsv"
    sha256sum -- "$suite"/{plan,results,timing,gates,metrics}.tsv "$suite/pins.sha256" >> "$out/pins.sha256"
    # Check the archived plan pin even when the suite and original executable have moved.
    awk -v sha="$(hash "$suite/plan.tsv")" '$1==sha && /\/plan.tsv$/{n++} END{exit n!=1}' \
        "$suite/pins.sha256" || die "invalid original plan pin"
    awk -f "$here/bench-gates.awk" "$suite/plan.tsv" "$suite/results.tsv" | cmp - "$suite/gates.tsv"
    "$here/benchmark-metrics.sh" "$suite" | cmp - "$suite/metrics.tsv"
    awk -v suite="$i" -f "$here/benchmark-resume-plan.awk" "$targets" "$founders" "$suite/plan.tsv" >> "$out/candidates.tsv"
done
awk -F '\t' -v cases="$cases" '
    BEGIN { n=split(cases,a,","); for(i=1;i<=n;++i)if(need[a[i]]++)exit 1 }
    !n || ($4 in need) { print; seen[$4]++ }
    END { for(c in need)if(!seen[c])exit 1; if(!NR)exit 1 }
' "$out/candidates.tsv" >> "$out/plan.tsv" || die "missing or duplicate fresh case"
sha256sum -- "$out"/{suites,limits,plan}.tsv >> "$out/pins.sha256"
mapfile -t todo < <(tail -n +2 "$out/plan.tsv")
read_chain() {
    IFS=$'\t' read -r chain i tag id founder initial target_l target_u obs ref <<< "$1"
    suite=${suites[i]} base=$out/$chain
    dir=$suite/$tag run=$suite/$tag/run
}
native() {
    local phase=$1 code=0
    shift
    printf '%q ' PATH=/nonexistent "$binary" "$@" > "$phase.cmd"
    printf '\n' >> "$phase.cmd"
    local TIMEFORMAT=$'%R\t%U\t%S'
    { time PATH=/nonexistent "$binary" "$@" > "$phase.stdout" 2> "$phase.stderr" || code=$?; } 2> "$phase.timing"
    tab "$chain" "$pass" "$phase" "$code" "$(< "$phase.timing")" >> "$base/timing.tsv"
    [[ $code == 0 || ( $phase == certify && $code == 3 ) ]] || die "$chain pass $pass $phase failed ($code)"
}
# TSV timings have millisecond resolution. Keep independent and internal replay separate.
clock_fields() { awk -F '\t' 'NF==3 {printf "%.3f\t%.3f\n",$1,$2+$3; ok++} END{exit ok!=1}' "$1"; }
# Discovery information is advisory. Record it separately from the native
# verification fields. Old frozen suites have no discovery sidecar or keys.
track_state() {
    local data stats state=- bytes=0 restored checkpointed rest
    data=$(sed -n 's/^.*"discovery":[[:space:]]*\({[^{}]*}\).*$/\1/p' "$current/RESULT.json")
    if [[ $data == *'"checkpointed":'* ]]; then
        stats=$(awk -v keys='restored checkpointed state_skipped start_pass passes state_rows state_work' \
            -f "$here/bench-json.awk" <<< "$data")
    else
        stats=$(tab - - - - - - -)
    fi
    if [[ -e $current/discovery.bin ]]; then
        read -r restored checkpointed rest <<< "$stats"
        [[ -f $current/discovery.bin && ! -L $current/discovery.bin && $checkpointed == true ]] ||
            die "$chain unexpected discovery file"
        state=$(hash "$current/discovery.bin")
        bytes=$(stat -c '%s' "$current/discovery.bin")
        sha256sum -- "$current/discovery.bin" >> "$base/input.sha256"
    fi
    tab "$chain" "$pass" "$current" "$state" "$bytes" "$stats" >> "$base/state.tsv"
}
stage() {
    track_state
    tab "$chain" "$pass" "$id" "$low" "$high" "$ua" "$owner_l" "$owner_u" "$current" "$proof" "$parent_sha" \
        "$cert_l" "$cert_u" "$version" "$prod" "$check" "$replay" "$peak" "$rpeak" "$elapsed" \
        "$pw" "$pc" "$vw" "$vc" "$aw" "$ac" "$best_sha" "$tree_sha" >> "$base/stages.tsv"
}
chain_trial() {
    read_chain "$1"
    mkdir -- "$base"
    cd "$base"
    local verify=(--verify-work "$external" --seconds "$replay_seconds" --memory-mib "$memory")
    local pass=0 current owner_l owner_u proof parent_sha=- version best_sha
    local low high ua cert_l cert_u elapsed prod check peak replay=- rpeak=- pw pc vw vc aw ac
    # Fresh inputs only. The initial solution has to replay independently
    # and carry the selected founder with no external proof, plan or donor.
    pin "$run/source.pb" "$founder"
    [[ $(fields "$run/RUN.json" prior) == false && -s $dir/solve.cmd ]] || die "$chain unexpected prior"
    if grep -Eq '(^|[[:space:]])--(prior|donor|plan)([[:space:]=]|$)' "$dir/solve.cmd"; then
        die "$chain unexpected hints"
    fi
    sha256sum -- "$dir"/{solve.cmd,solve.stdout,verify.stdout,timing.tsv} "$run"/{RUN.json,RESULT.json,source.pb,witness.pb} > input.sha256
    for part in certificate evidence; do
        [[ -d $run/$part ]] || continue
        [[ ! -e $run/$part/plan.txt && ! -e $run/$part/witness.pb ]] || die "$chain external certificate input"
        sha256sum -- "$run/$part"/{RESULT.json,source.pb,proof.txt} >> input.sha256
    done
    native audit verify --solution "$run" "${verify[@]}"
    for report in "$dir/solve.stdout" "$dir/verify.stdout" "$run/RESULT.json"; do cmp -- "$report" audit.stdout; done
    row=$(fields audit.stdout 'verified lower_bound upper_bound lower_owner upper_owner source_sha256 observations_sha256 reference_sha256 upper_ua_available witness_sha256 witness_total actual_UA gap globally_optimal')
    read -r ok low high lo hi sh observed reference available literal total actual gap closed <<< "$row"
    [[ $ok == true && $observed == "$obs" && $reference == "$ref" && $sh == "$founder" && $high -le $initial ]] || die "$chain invalid identity"
    [[ $lo == certificate || $lo == evidence ]] || die "$chain invalid lower owner"
    [[ $hi == witness.pb || $hi == evidence || $hi == certificate ]] || die "$chain invalid upper owner"
    pin "$run/witness.pb" "$literal"
    cmp -- "$run/certificate/source.pb" "$run/witness.pb"
    if [[ -d $run/evidence ]]; then pin "$run/evidence/source.pb" "$founder"; fi
    ua=-
    if [[ $available == true ]]; then ua=$(fields audit.stdout upper_actual_ua); fi
    expected=$(tab "$tag" fresh "$id" "$initial" "$low" "$high" "$ua" "$gap" - "$closed" "$target_l" "$target_u" - - "$founder" "$lo" "$hi" "$total" "$actual")
    [[ $(one "$suite/results.tsv" "$tag") == "$expected" ]] || die "$chain changed fresh row"
    owner_l=$run/$lo owner_u=$run/$hi
    current=$owner_l
    proof=$(hash "$current/proof.txt")
    best_sha=$proof
    if [[ $hi == witness.pb ]]; then tree_sha=$literal; else tree_sha=$(hash "$owner_u/proof.txt"); fi
    row=$(fields "$current/RESULT.json" 'lower_bound upper_bound proof_version proof_sha256')
    read -r cert_l cert_u version saved <<< "$row"
    [[ $cert_l == "$low" && $saved == "$proof" && $cert_u -ge $high ]] || die "$chain changed lower evidence"
    costs=$(one "$suite/metrics.tsv" "$tag" | cut -f19-25,28)
    read -r prod check peak pw pc vw vc elapsed <<< "$costs"
    times=$(clock_fields audit.timing); read -r aw ac <<< "$times"
    stage
    aw=0 ac=0
    for ((pass=1; pass<=passes && low<high; ++pass)); do
        mkdir "$base/pass-$pass"
        cd "$base/pass-$pass"
        parent=$current parent_sha=$proof
        current=$PWD/run
        pin "$parent/proof.txt" "$parent_sha"
        native certify certify --resume "$parent" --out "$current" --work "$work" --verify-work "$internal" \
            --seconds "$seconds" --memory-mib "$memory"
        native verify verify --certificate "$current" "${verify[@]}"
        cmp -- certify.stdout run/RESULT.json
        cmp -- "$parent/source.pb" run/source.pb
        pin "$parent/proof.txt" "$parent_sha"
        core='verified lower_available upper_available lower_bound upper_bound proof_version proof_sha256 source_sha256 observations_sha256 reference_sha256 gap globally_optimal ua_available'
        row=$(fields verify.stdout "$core")
        [[ $(fields certify.stdout "$core") == "$row" ]] || die "$chain native report mismatch"
        read -r ok has_l has_u next_l next_u version proof sh observed reference gap closed available <<< "$row"
        [[ $ok == true && $has_l == true && $has_u == true && $observed == "$obs" && $reference == "$ref" ]] || die "$chain changed identities"
        pin run/source.pb "$sh"; pin run/proof.txt "$proof"
        [[ $next_l -ge $cert_l && $next_u -le $cert_u && $gap -eq next_u-next_l ]] || die "$chain certificate regressed"
        cert_l=$next_l cert_u=$next_u
        row=$(fields certify.stdout 'prior_proof_sha256 work verify_work peak_bytes elapsed_ns certify_work improvement_work')
        read -r prior prod check peak elapsed intake extra <<< "$row"
        row=$(fields verify.stdout 'status verify_work peak_bytes')
        read -r status replay rpeak <<< "$row"
        [[ $prior == "$parent_sha" && $status == verified && $prod -eq intake+extra && $prod -le $work &&
           $check -le $internal && $replay -le $external ]] || die "$chain failed lineage or budget"
        times=$(clock_fields certify.timing); read -r pw pc <<< "$times"
        times=$(clock_fields verify.timing); read -r vw vc <<< "$times"
        # Keep the first scoring owner on ties. The next restart always
        # consumes the latest verified directory, including its search state.
        if ((cert_l>low)); then low=$cert_l owner_l=$current best_sha=$proof; fi
        if ((cert_u<high)); then
            high=$cert_u owner_u=$current tree_sha=$proof ua=-
            if [[ $available == true ]]; then ua=$(fields verify.stdout actual_ua); fi
        fi
        ((low<=high && low<=target_u && high>=target_l)) || die "$chain incompatible bounds"
        sha256sum -- "$current"/{RESULT.json,proof.txt,source.pb} >> "$base/input.sha256"
        stage
    done
    sha256sum --quiet -c "$base/input.sha256"
    echo "$chain verified $low .. $high after $((pass-1)) resumed passes"
    touch "$base/complete"
}
bad=0 active=0
for item in "${todo[@]}"; do
    ( chain_trial "$item" ) &
    ((++active))
    if ((active>=jobs)); then wait -n || bad=1; active=$((active-1)); fi
done
while ((active)); do wait -n || bad=1; active=$((active-1)); done
tab chain pass case lower upper upper_UA lower_owner upper_owner state proof_sha256 prior_proof_sha256 \
    cert_lower cert_upper version proof_work internal_verify_work certificate_replay_work peak_bytes replay_peak_bytes \
    elapsed_ns produce_s produce_cpu_s replay_s replay_cpu_s audit_s audit_cpu_s lower_sha256 upper_sha256 > "$out/stages.tsv"
tab chain pass phase exit wall_s user_s system_s > "$out/timing.tsv"
tab chain pass state state_sha256 state_bytes restored checkpointed state_skipped start_pass passes state_rows state_work > "$out/state.tsv"
for item in "${todo[@]}"; do
    read_chain "$item"
    if [[ -s $base/timing.tsv ]]; then cat "$base/timing.tsv" >> "$out/timing.tsv"; fi
    if [[ -s $base/stages.tsv ]]; then cat "$base/stages.tsv" >> "$out/stages.tsv"; fi
    if [[ -s $base/state.tsv ]]; then cat "$base/state.tsv" >> "$out/state.tsv"; fi
    if [[ ! -f $base/complete ]]; then echo "FAILED $chain" >&2; bad=1; fi
done
sha256sum --quiet -c "$out/pins.sha256" || bad=1
((bad==0)) || die "incomplete run, inspect per-trial logs"
awk -v passes="$passes" -v strict="$strict" -v results="$out/results.tsv" -f "$here/benchmark-resume-summary.awk" \
    "$out/plan.tsv" "$out/stages.tsv" > "$out/gates.tsv" || bad=1
cat "$out/gates.tsv"
exit "$bad"
