#!/usr/bin/env bash
# Research-side acceptance and measurement only. Never copy into the public tree.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
die() { echo "benchmark: $*" >&2; exit 1; }
usage() {
    cat <<'HELP'
publication/benchmark.sh --binary FILE --results-root DIR --out NEW_DIR [options]

  --mode all|inputs|replay|warm|fresh|checkpoint
                                      All runs replay, warm and fresh. Checkpoint
                                      is separate. Inputs checks all pins only.
  --cases d1,d5,Startmat               Default d1 through d10 and Startmat.
  --jobs N                             Concurrent trials, default 1.
  --threads N --memory-mib N --seed N  Per process, defaults 1, 4096, 799403361.
  --seconds N [--refine]               Solve per founder, default 60. Checkpoint
                                      uses 360 with --refine unless overridden.
  --startmat-seconds N                 Separate solve cap for Startmat.
  --work N --verify-work N             Solve overrides, otherwise defaults.
  --warm-seconds N                     Warm d4 TBR optimization, default 120.
  --replay-seconds N --replay-work N   Per verify, defaults 600 and 120000000000.
  --require-frontier                   Also fail if any fresh endpoint falls short.

Input archives are read-only. The output path must not exist. Success requires
every requested native check, the historical owner values, and 14227 or better
on warm d4 if selected. Checkpoint requires retention of both prior endpoints.
Fresh attainment is reported independently in gates.tsv.
HELP
}
mode=all binary= root= out= cases=d1,d2,d3,d4,d5,d6,d7,d8,d9,d10,Startmat
jobs=1 threads=1 memory=4096 seed=799403361 seconds= startmat_seconds= warm_seconds=120 refine=0
replay_seconds=600 replay_work=120000000000 require_frontier=0 extra=()
while (($#)); do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --refine) refine=1; shift; continue ;;
        --require-frontier) require_frontier=1; shift; continue ;;
    esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$2 ;;
        --results-root) root=$2 ;;
        --out) out=$2 ;;
        --mode) mode=$2 ;;
        --cases) cases=${2//startmat/Startmat} ;;
        --jobs|--threads|--memory-mib|--seconds|--warm-seconds|--startmat-seconds|--seed|--work|--verify-work|--replay-seconds|--replay-work)
            [[ $2 =~ ^[1-9][0-9]*$ ]] || die "positive integer required for $1"
            case "$1" in
                --jobs) jobs=$2 ;;
                --threads) threads=$2 ;;
                --memory-mib) memory=$2 ;;
                --seconds) seconds=$2 ;;
                --warm-seconds) warm_seconds=$2 ;;
                --startmat-seconds) startmat_seconds=$2 ;;
                --seed) seed=$2 ;;
                --replay-seconds) replay_seconds=$2 ;;
                --replay-work) replay_work=$2 ;;
                *) extra+=("$1" "$2") ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
case "$mode" in
    all|inputs|warm|fresh|replay) seconds=${seconds:-60} ;;
    checkpoint) seconds=${seconds:-360}; refine=1 ;;
    *) die "unknown mode $mode" ;;
esac
if ((refine)); then extra+=(--refine); fi
[[ -d $root && -n $out ]] || die "supply --results-root and --out"
root=$(realpath -e -- "$root")
if [[ $mode != inputs ]]; then
    [[ -f $binary && -x $binary ]] || die "supply --binary pointing to the installed larch3"
    binary=$(realpath -e -- "$binary")
fi
out=$(realpath -m -- "$out")
mkdir -- "$out" || die "output directory must be new"
register=$root/atg-horizons.MyeWrJQf/release/final-replay.tsv
targets=$here/../docs/atg/horizons_intervals.tsv
founders=$here/benchmark-founders.tsv
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "missing file or hash mismatch at $1"; }
pin "$register" d689a5032e106d456d14f4a4a3643f28c08ad4109e769cb96360487134c02669
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
pin "$founders" 94af0ffc5179fea778eb1b77106ccf4852cc9860c1c65887f7f54899e430bf3b
awk -v mode="$mode" -v cases="$cases" -f "$here/bench-select.awk" "$targets" "$register" "$founders" > "$out/plan.tsv"
sha256sum -- "$register" "$targets" "$founders" "$here/benchmark.sh" "$here/benchmark-metrics.sh" "$here"/bench-*.awk "$out/plan.tsv" > "$out/pins.sha256"
if [[ $mode != inputs ]]; then sha256sum -- "$binary" >> "$out/pins.sha256"; fi

# Validate the selected source plans up front. The JSON files also pin the
# original absolute locations, but the mirrored archive itself may be moved.
read_trial() {
    IFS=$'\t' read -r tag kind id src pin_src initial initial_ua want_l want_u want_ua version proof pin_proof witness pin_witness obs ref pin_prior <<< "$1"
    src=$root/$src
}
mapfile -t todo < <(tail -n +2 "$out/plan.tsv")
for item in "${todo[@]}"; do
    read_trial "$item"
    pin "$src" "$pin_src"
    case "$kind" in
        replay)
            pin "$root/$proof" "$pin_proof"
            if [[ $witness != - ]]; then pin "$root/$witness" "$pin_witness"; fi ;;
        checkpoint)
            prior=$root/${proof%/*}
            pin "$prior/source.pb" "$pin_prior"
            pin "$prior/proof.txt" "$pin_proof"
            if [[ $id == Startmat ]]; then pin "$prior/witness.pb" "$pin_src"; fi ;;
        fresh)
            suite=$root/same-tree-drift-qualification.lvUGGl18
            IFS=$'\t' read -r plan_sha start_sha < <(awk -F '\t' -v c="$id" '$1==c {print $6 "\t" $7}' "$founders")
            pin "$suite/suite-v2/${id,,}/larch/PLAN.json" "$plan_sha"
            pin "$suite/founders/${id,,}/INITIAL.json" "$start_sha" ;;
    esac
done
echo "Pinned ${#todo[@]} selected trials under $out"
if [[ $mode == inputs ]]; then exit 0; fi

# Each trial has a private working directory. Accept bounded producer exits
# only when the separate verification succeeds. A verifier must exit zero.
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
run_native() {
    local phase=$1 code=0
    shift
    printf '%q ' PATH=/nonexistent "$binary" "$@" > "$phase.cmd"
    printf '\n' >> "$phase.cmd"
    local TIMEFORMAT=$'%R\t%U\t%S'
    { time PATH=/nonexistent "$binary" "$@" > "$phase.stdout" 2> "$phase.stderr" || code=$?; } 2> "$phase.timing"
    printf '%s\t%s\t%s\t%s\n' "$tag" "$phase" "$code" "$(< "$phase.timing")" >> timing.tsv
    [[ $code == 0 || ( $phase != verify && $code == 3 ) ]] || die "$tag $phase exited $code"
}
read_certificate() {
    local row
    row=$(fields verify.stdout 'status verified proof_version lower_available upper_available ua_available globally_optimal lower_bound upper_bound actual_ua gap observations_sha256 reference_sha256 source_sha256 proof_sha256 verify_work peak_bytes')
    IFS=$'\t' read -r status verified v l_av u_av ua_av closed l u ua gap observed reference source_hash proof_hash verified_work peak <<< "$row"
    [[ $status == verified && $verified == true && $l_av == true && $u_av == true && $ua_av == true ]] || die "$tag incomplete certificate"
    pin "$verified_source" "$source_hash"
    pin "$verified_proof" "$proof_hash"
    if [[ -n $verified_witness ]]; then pin "$verified_witness" "$(fields verify.stdout witness_sha256)"; fi
}
run_trial() {
    read_trial "$1"
    mkdir "$out/$tag"
    cd "$out/$tag"
    local args=(--verify-work "$replay_work" --seconds "$replay_seconds" --memory-mib "$memory")
    local common=(--source "$src" --out "$PWD/run" --threads "$threads" --seed "$seed" --memory-mib "$memory")
    local owner_l=$tag owner_u=$tag witness_total=- witness_ua=- upper_ua=-
    local trial_seconds=$seconds verified_witness= verified_source= verified_proof= v=- verified_work=- peak=- result
    case "$kind" in
        replay)
            verified_source=$src verified_proof=$root/$proof
            if [[ $witness != - ]]; then verified_witness=$root/$witness; args+=(--witness "$verified_witness"); fi
            run_native verify verify --source "$src" --proof "$verified_proof" "${args[@]}"
            read_certificate
            upper_ua=$ua
            [[ $l == "$want_l" && $u == "$want_u" && $ua == "$want_ua" && $v == "$version" ]] || die "$tag changed historical receipt" ;;
        warm)
            run_native optimize optimize "${common[@]}" --seconds "$warm_seconds" --refine --tbr-work 2000000000 --tbr-passes 3
            [[ $(fields run/RESULT.json opening_total) == "$initial" ]] || die "wrong d4 opening"
            run_native certify certify --source "$src" --witness "$PWD/run/witness.pb" --out "$PWD/certificate" \
                --memory-mib "$memory" --seconds "$warm_seconds" --work 24000000 --verify-work 100000000
            run_native verify verify --certificate "$PWD/certificate" "${args[@]}"
            verified_source=$src verified_proof=certificate/proof.txt verified_witness=run/witness.pb
            read_certificate
            owner_l=certificate owner_u=run/witness.pb witness_total=$u witness_ua=$ua upper_ua=$ua
            [[ $(fields run/RESULT.json 'upper_bound actual_UA') == "$u"$'\t'"$ua" && $u -le $want_u && $ua == "$want_ua" ]] || die "$tag missed checked target" ;;
        fresh|checkpoint)
            if [[ $kind == checkpoint ]]; then common+=(--prior "$root/${proof%/*}"); fi
            if [[ $id == Startmat && -n $startmat_seconds ]]; then trial_seconds=$startmat_seconds; fi
            run_native solve solve "${common[@]}" --seconds "$trial_seconds" "${extra[@]}"
            run_native verify verify --solution "$PWD/run" "${args[@]}"
            cmp run/RESULT.json verify.stdout && cmp run/RESULT.json solve.stdout || die "$tag report mismatch"
            result=$(fields verify.stdout 'verified lower_bound upper_bound actual_UA globally_optimal gap observations_sha256 reference_sha256 witness_sha256 witness_total lower_owner upper_owner source_sha256 upper_ua_available')
            IFS=$'\t' read -r verified l u witness_ua closed gap observed reference witness_hash witness_total owner_l owner_u source_hash available <<< "$result"
            [[ $source_hash == "$pin_src" ]] || die "$tag replay used a different input"
            [[ $verified == true && $u -le $initial ]] || die "$tag invalid or regressed tree"
            pin run/source.pb "$pin_src"
            pin run/witness.pb "$witness_hash"
            [[ $witness_total =~ ^[0-9]+$ && $witness_ua =~ ^[0-9]+$ && $witness_total -ge $u ]] || die "$tag invalid literal"
            if [[ $available == true ]]; then upper_ua=$(fields verify.stdout upper_actual_ua); fi
            if [[ $owner_u == witness.pb ]]; then
                [[ $witness_total == "$u" && $upper_ua == "$witness_ua" ]] || die "$tag literal owner mismatch"
            fi
            if [[ $kind == checkpoint ]]; then
                [[ $(fields run/RUN.json prior) == true ]] || die "$tag missing prior"
                pin run/evidence/source.pb "$pin_prior"
                pin run/evidence/proof.txt "$pin_proof"
                if [[ $id == Startmat ]]; then pin run/evidence/witness.pb "$pin_src"; fi
            else
                [[ $(fields run/RUN.json prior) == false ]] || die "$tag unexpected prior"
            fi ;;
    esac
    [[ $observed == "$obs" && $reference == "$ref" ]] || die "$tag observation or reference mismatch"
    [[ $l =~ ^[0-9]+$ && $u =~ ^[0-9]+$ && $upper_ua =~ ^([0-9]+|-)$ && $gap =~ ^[0-9]+$ ]] || die "$tag invalid endpoint"
    [[ $gap -eq u-l && $l -le $want_u && $u -ge $want_l ]] || die "$tag inconsistent bounds"
    [[ ( $closed == true && $l == "$u" ) || ( $closed == false && $l != "$u" ) ]] || die "$tag optimality mismatch"
    pin "$src" "$pin_src"
    local row=("$tag" "$kind" "$id" "$initial" "$l" "$u" "$upper_ua" "$gap" "$v" "$closed" "$want_l" "$want_u"
               "$verified_work" "$peak" "$pin_src" "$owner_l" "$owner_u" "$witness_total" "$witness_ua")
    (IFS=$'\t'; printf '%s\n' "${row[*]}") > row.tsv
    printf '%-22s verified %s .. %s, upper UA %s\n' "$tag" "$l" "$u" "$upper_ua"
}

# Do not hide a failed job behind the status of the last successful worker.
bad=0 active=0
for item in "${todo[@]}"; do
    ( run_trial "$item" ) &
    ((++active))
    if ((active>=jobs)); then wait -n || bad=1; active=$((active-1)); fi
done
while ((active)); do wait -n || bad=1; active=$((active-1)); done
printf 'trial\tkind\tcase\tinitial\tlower\tupper\tupper_UA\tgap\tversion\toptimal\ttarget_lower\ttarget_upper\treplay_work\treplay_peak_bytes\tsource_file_sha256\tlower_owner\tupper_owner\twitness_total\twitness_UA\n' > "$out/results.tsv"
printf 'trial\tphase\texit\twall_s\tuser_s\tsystem_s\n' > "$out/timing.tsv"
for item in "${todo[@]}"; do
    tag=${item%%$'\t'*}
    if [[ -s $out/$tag/timing.tsv ]]; then cat "$out/$tag/timing.tsv" >> "$out/timing.tsv"; fi
    if [[ -s $out/$tag/row.tsv ]]; then cat "$out/$tag/row.tsv" >> "$out/results.tsv"
    else echo "FAILED $tag" >&2; bad=1; fi
done
awk -v strict="$require_frontier" -f "$here/bench-gates.awk" "$out/plan.tsv" "$out/results.tsv" > "$out/gates.tsv" || bad=1
cat "$out/gates.tsv"
"$here/benchmark-metrics.sh" "$out" > "$out/metrics.tsv" || bad=1
sha256sum --quiet -c "$out/pins.sha256" || bad=1
exit "$bad"
