#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
cat <<'HELP'
publication/benchmark-challengers.sh --binary FILE --r5 DIR --out NEW_DIR [options]
  --cases d7,d10 --arms plain,fractional,early
  --cpus 0,2           Optional. One worker per CPU, otherwise serial.
  --work 96000000000 --seconds 3600 --verify-work 120000000000
  --starter-work N     Optional, uses the native default when omitted.
  --memory-mib 4096
HELP
}
die() { echo "benchmark-challengers: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -f $1 && $(hash "$1") == "$2" ]] || die "file changed or missing at $1"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
executable() { [[ -x $1 && -f $1 ]] || die "expected executable $1"; realpath -e -- "$1"; }
binary= r5= out= cases=d7,d10 arms=plain,fractional,early cpus=-
work=96000000000 seconds=3600 verify_work=120000000000 memory=4096 starter=
while (($#)); do
    case "$1" in -h|--help) usage; exit 0 ;; esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(executable "$2") ;;
        --r5) r5=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --cases) cases=$2 ;;
        --arms) arms=$2 ;;
        --cpus) cpus=$2 ;;
        --work|--seconds|--starter-work|--verify-work|--memory-mib)
            [[ $2 =~ ^[1-9][0-9]{0,14}$ ]] || die "invalid $1"
            case "$1" in
                --work) work=$2 ;;
                --seconds) seconds=$2 ;;
                --starter-work) starter=$2 ;;
                --verify-work) verify_work=$2 ;;
                --memory-mib) memory=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -n $binary && -d $r5 && -n $out ]] || die "supply --binary, --r5 and --out"
((${starter:-0}<=work)) || die "starter work exceeds total"
[[ $arms =~ ^(plain|fractional|early)(,(plain|fractional|early))*$ ]] || die "invalid arms"
[[ $cpus == - || $cpus =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die "invalid cpus"
IFS=, read -ra modes <<< "$arms"
IFS=, read -ra pool <<< "$cpus"
for list in "$arms" "$cpus"; do
    [[ -z $(tr , '\n' <<< "$list" | sort | uniq -d) ]] || die "duplicate in $list"
done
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
tab binary_sha256 arms cpus work seconds verify_work starter_work memory_mib > "$out/limits.tsv"
tab "$(hash "$binary")" "$arms" "$cpus" "$work" "$seconds" "$verify_work" "${starter:--}" "$memory" >> "$out/limits.tsv"
sha256sum -- "$binary" "$here"/{benchmark-challengers.sh,bench-json.awk,benchmark-banks.object.awk,benchmark-certify-plan.awk} \
    "$out"/{plan,limits}.tsv > "$out/pins.sha256"

native() {
    local phase=$1 code=0 TIMEFORMAT=$'%R\t%U\t%S'
    shift
    printf '%q ' PATH=/nonexistent "$binary" "$@" > "$phase.cmd"
    printf '\n' >> "$phase.cmd"
    { time PATH=/nonexistent "$binary" "$@" > "$phase.json" 2> "$phase.stderr" || code=$?; } 2> "$phase.timing"
    [[ $code == 0 || ( $phase == certify && $code == 3 ) ]] ||
        die "$step $phase failed ($code), see $PWD/$phase.stderr"
}
core='verified lower_available upper_available lower_bound upper_bound gap globally_optimal actual_ua proof_version proof_sha256 source_sha256 observations_sha256 reference_sha256'
start='starter_policy starter_work_limit starter_time_ns starter_lower starter_blocks starter_intrinsic'
cost='work certify_work improvement_work verify_work peak_bytes elapsed_ns'
metrics='status restored branch_percent branch_work guard_work early_attempted passes first_round_work first_round_lower last_pack_n last_pack_d survivors guard_points guard_cores guard_offered guard_added guard_truncated'
metrics+=' early_limited early_proved early_pass early_target early_work early_ns early_nodes early_rows early_repairs early_violations early_added early_point_work early_point_ns early_gain_work early_gain_ns early_gain_lower'
tab case arm cpu lower upper gap source_sha256 proof_sha256 historical_lower premises_sha256 \
    "$start $cost $metrics" replay_work replay_peak_bytes produce_seconds replay_seconds | tr ' ' '\t' > "$out/results.tsv"

trial() (
    local arm=$2 cpu=$3 flags=()
    read -r id target ceiling _ bound _ _ owner _ _ tree obs ref _ <<< "$1"
    step=$id/$arm
    mkdir -p -- "$out/$step"; cd "$out/$step"
    echo "Starting $step on CPU $cpu" >&2
    case "$arm" in
        fractional) flags+=(--guards) ;;
        early) flags+=(--early-challenger) ;;
    esac
    if [[ -n $starter ]]; then flags+=(--starter-work "$starter"); fi
    [[ $owner == cold/fresh-"$id" ]] || die "unexpected R5 owner"
    cp -- "$r5/$owner/run/witness.pb" input.pb
    pin input.pb "$tree"
    native certify certify --source "$PWD/input.pb" --out "$PWD/run" --branch-percent 0 "${flags[@]}" \
        --seconds "$seconds" --work "$work" --verify-work "$verify_work" --memory-mib "$memory"
    cmp -- certify.json run/RESULT.json
    cmp -- input.pb run/source.pb
    mkdir replay
    cp -- run/{source.pb,proof.txt} replay/
    native verify verify --certificate "$PWD/replay" --verify-work "$verify_work" --seconds "$seconds" --memory-mib "$memory"
    actual=$(fields verify.json "$core")
    [[ $actual == "$(fields certify.json "$core")" && $(fields verify.json status) == verified ]] || die "$step replay mismatch"
    read -r ok has_l has_u low high gap optimal ua version proof raw observed reference <<< "$actual"
    [[ $ok == true && $has_l == true && $has_u == true && $observed == "$obs" && $reference == "$ref" &&
       $raw == "$tree" && $high == "$bound" ]] || die "$step wrong identity"
    pin replay/proof.txt "$proof"; pin replay/source.pb "$tree"
    ((high>=low && gap==high-low && high>=target && low<=ceiling)) || die "$step inconsistent interval"
    prices=$(fields certify.json "$cost")
    read -r total initial extra internal _ <<< "$prices"
    replay=$(fields verify.json 'verify_work peak_bytes')
    read -r check _ <<< "$replay"
    ((total==initial+extra && total<=work && internal<=verify_work && check<=verify_work)) || die "$step inconsistent work"
    awk -v name=discovery -f "$here/benchmark-banks.object.awk" certify.json > discovery.json
    info=$(fields discovery.json "$metrics")
    read -r status restored branch reserved guards attempted _ <<< "$info"
    [[ $status != failed && $status != rejected && $restored == false && $branch == 0 && $reserved == 0 &&
       ( $arm != plain || $guards == 0 ) && ( $arm == early || $attempted == false ) ]] || die "$step unexpected discovery"
    # Preserve structural premises and starter charges, excluding variable timing and promoted rows.
    premises=$(awk '
        /^topology_certify( |_hybrid |_weight_(row|site|dual) )/ {next}
        /^topology_certify_stage / {sub(/ elapsed_ns=[0-9]+/, "")}
        {print}' replay/proof.txt | sha256sum | cut -d' ' -f1)
    opening=$(fields certify.json "$start")
    tab "$id" "$arm" "$cpu" "$low" "$high" "$gap" "$tree" "$proof" "$target" "$premises" \
        "$opening" "$prices" "$info" "$replay" "$(cut -f1 certify.timing)" "$(cut -f1 verify.timing)" > result.tsv
    sha256sum -- "$PWD"/{*.json,*.cmd,*.timing,result.tsv,replay/*} > trial.sha256
    echo "$step replayed [$low,$high]" >&2
)
worker() {
    local cpu=${pool[$1]} n=0 i j
    if [[ $cpu != - ]]; then taskset -cp "$cpu" "$BASHPID" >/dev/null; fi
    for ((j=0; j<${#modes[@]}; ++j)); do
        for i in "${!todo[@]}"; do
            if ((n % ${#pool[@]} == $1)); then trial "${todo[i]}" "${modes[(j+i)%${#modes[@]}]}" "$cpu"; fi
            ((++n))
        done
    done
}
pids=() failed=0
for k in "${!pool[@]}"; do worker "$k" & pids+=("$!"); done
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
((failed==0)) || die "incomplete campaign"
for row in "${todo[@]}"; do
    for arm in "${modes[@]}"; do
        dir="$out/${row%%$'\t'*}/$arm"
        cat "$dir/result.tsv" >> "$out/results.tsv"
        cat "$dir/trial.sha256" >> "$out/pins.sha256"
    done
done
sha256sum --quiet -c "$out/pins.sha256"
awk -F '\t' '
function delta(other) {
    return (matched && "early" in lb && other in lb) ? lb["early"] - lb[other] : "-"
}
function emit() {
    if (!id) return
    matched=(count>1 && !different)
    print id,matched,lb["plain"],lb["fractional"],lb["early"],delta("plain"),delta("fractional"),point,gain
}
NR==1 {
    OFS=FS
    for(i=1;i<=NF;i++) f[$i]=i
    print "case","matched","plain","fractional","early","early_vs_plain","early_vs_fractional","early_point_work","supported_gain_work"
    next
}
$1!=id {
    emit()
    id=$1; delete lb; count=different=0; gain=point="-"
}
{
    key=$7 FS $(f["certify_work"])
    for(i=f["premises_sha256"];i<=f["starter_intrinsic"];i++) key=key FS $i
    if (count++ && key!=prev) different=1
    prev=key; lb[$2]=$4
    if ($2=="early") {
        if ($(f["early_point_work"])>0) point=$(f["early_point_work"])
        floor_value=$(f["early_gain_lower"])
        if (floor_value>$(f["early_target"]) && floor_value<=$4 && $(f["early_gain_work"])>0) gain=$(f["early_gain_work"])
    }
}
END {emit()}' "$out/results.tsv" > "$out/comparison.tsv"
sha256sum -- "$out"/{results,comparison}.tsv >> "$out/pins.sha256"
cat "$out/comparison.tsv"
