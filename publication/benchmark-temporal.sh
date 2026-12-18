#!/usr/bin/env bash
# Research harness. Freeze source, receipt and bank before starting any arm.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
usage() {
cat <<'HELP'
publication/benchmark-temporal.sh --binary FILE --out NEW_DIR [options]
  --r5 DIR     R5 archive for cold1 through cold10
  --r7 DIR     R7 archive for control7 and control7b
  --parents FILE    Extra TSV rows name, case, absolute run directory
  --inputs cold7,cold10,control7,control7b     Select built-in or extra names
  --arms plain,guards,refit,early,deferred,temporal
  --cpus 0,2   Optional, one worker per CPU. Otherwise serial.
  --work 96000000000 --late-work 96000000000 --starter-work 2400000000
  --seconds 3600 --verify-work 120000000000 --memory-mib 4096
HELP
}
die() { echo "benchmark-temporal: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -s $1 && $(hash "$1") == "$2" ]] || die "file changed or missing at $1"; }
binary= r5= r7= parents= out= cpus=- inputs=cold7,cold10,control7,control7b
arms=plain,guards,refit,early,deferred,temporal
work=96000000000 late=96000000000 starter=2400000000 seconds=3600 verify=120000000000 memory=4096
while (($#)); do
    case "$1" in -h|--help) usage; exit 0 ;; esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --r5) r5=$(realpath -e -- "$2") ;;
        --r7) r7=$(realpath -e -- "$2") ;;
        --parents) parents=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --inputs) inputs=$2 ;;
        --arms) arms=$2 ;;
        --cpus) cpus=$2 ;;
        --work|--late-work|--seconds|--starter-work|--verify-work|--memory-mib)
            [[ $2 =~ ^[1-9][0-9]{0,14}$ ]] || die "invalid $1"
            case "$1" in
                --work) work=$2 ;;
                --late-work) late=$2 ;;
                --seconds) seconds=$2 ;;
                --starter-work) starter=$2 ;;
                --verify-work) verify=$2 ;;
                --memory-mib) memory=$2 ;;
            esac ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -x $binary && -f $binary && -n $out ]] || die "supply --binary and --out"
[[ $inputs =~ ^[A-Za-z0-9][A-Za-z0-9._-]*(,[A-Za-z0-9][A-Za-z0-9._-]*)*$ ]] || die "invalid inputs"
[[ $arms =~ ^(plain|guards|refit|early|deferred|temporal)(,(plain|guards|refit|early|deferred|temporal))*$ ]] || die "invalid arms"
[[ $cpus == - || $cpus =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die "invalid cpus"
for list in "$inputs" "$arms" "$cpus"; do
    [[ -z $(tr , '\n' <<< "$list" | sort | uniq -d) ]] || die "duplicate in $list"
done
IFS=, read -ra names <<< "$inputs"
IFS=, read -ra modes <<< "$arms"
IFS=, read -ra pool <<< "$cpus"
targets=$here/../docs/atg/horizons_intervals.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
mkdir -- "$out"
sha256sum -- "$binary" "$here"/{benchmark-temporal.sh,bench-json.awk,benchmark-banks.object.awk} "$targets" > "$out/pins.sha256"
if [[ -n $parents ]]; then
    sha256sum -- "$parents" >> "$out/pins.sha256"
    awk -F '\t' '
        NR==1 && $1=="name" && $2=="case" {next}
        NF!=3 || $1!~/^[A-Za-z0-9][A-Za-z0-9._-]*$/ || $1~/^(cold([1-9]|10)|control7b?)$/ ||
        seen[$1]++ || $2!~/^d([1-9]|10)$/ || $3!~/^\// {print "bad parent row " NR > "/dev/stderr"; exit 1}
        {print}' "$parents" > "$out/parents.tsv"
fi
tab arms cpus work late_work starter_work seconds verify_work memory_mib > "$out/limits.tsv"
tab "$arms" "$cpus" "$work" "$late" "$starter" "$seconds" "$verify" "$memory" >> "$out/limits.tsv"
tab name case mode source_sha256 parent_proof parent_state parent_lower upper historical_lower observations_sha256 reference_sha256 path > "$out/roster.tsv"
identity='verified lower_available upper_available ua_available globally_optimal lower_bound upper_bound actual_ua gap proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
invoke() {
    local phase=$1 code=0
    shift
    printf '%q ' PATH=/nonexistent "$binary" "$@" > "$phase.cmd"
    printf '\n' >> "$phase.cmd"
    PATH=/nonexistent "$binary" "$@" > "$phase.json" 2> "$phase.stderr" || code=$?
    [[ $code == 0 || ( $phase == producer && $code == 3 ) ]] || die "$PWD/$phase failed ($code)"
}
# Run in the trial or seed directory. Read back only checked endpoints.
replay() {
    local rec=$1 ok a b c optimal ua gap version raw found observed reference
    mkdir replay
    cp -- "$rec"/{source.pb,proof.txt} replay/
    invoke checked verify --certificate "$PWD/replay" --verify-work "$verify" --seconds "$seconds" --memory-mib "$memory"
    actual=$(fields checked.json "$identity")
    read -r ok a b c optimal low high ua gap version raw found observed reference <<< "$actual"
    [[ $ok == true && $a == true && $b == true && $c == true && $observed == "$obs" && $reference == "$ref" &&
       $raw == "$source" && $ua == "$expected_ua" && $(fields checked.json status) == verified ]] || die "$PWD identity mismatch"
    pin replay/proof.txt "$found"; pin replay/source.pb "$source"
    cmp -- "$rec/source.pb" replay/source.pb; cmp -- "$rec/proof.txt" replay/proof.txt
    checked=$(fields checked.json verify_work)
    ((low<=high && gap==high-low && checked<=verify)) || die "$PWD invalid replay"
    [[ $optimal == true && $gap == 0 || $optimal == false && $gap != 0 ]] || die "$PWD bad closure"
    proof=$found
}
freeze() (
    local name=$1 mode=late prior=- state=- low=- root= record
    mkdir -p -- "$out/$name/seed"; cd "$out/$name/seed"
    case "$name" in
        cold[1-9]|cold10)
            [[ -n $r5 && $starter -le $work ]] || die "cold starts require --r5 and starter-work <= work"
            pin "$r5/SHA256SUMS" cd0024e95126e97f28747a9d459f7a166cd26ae062e76e97bd5bd239583fac3c
            mode=cold id=d${name#cold} root=$r5
            dir="$r5/cold/fresh-$id/run"
            ;;
        control7|control7b)
            [[ -n $r7 ]] || die "control7 and control7b require --r7"
            pin "$r7/SHA256SUMS" a808eb50288721406aaf55f46e577decc4f58e8c689d5fb6ab1ae887cc636789
            id=d7 root=$r7 dir=$r7/$name/run
            ;;
        *)
            [[ -n $parents ]] || die "unknown input $name"
            record=$(awk -F '\t' -v n="$name" '"_" $1=="_" n {print}' "$out/parents.tsv")
            [[ -n $record ]] || die "unknown input $name"
            IFS=$'\t' read -r _ id dir <<< "$record"
            ;;
    esac
    read -r target high expected_ua obs ref < <(awk -v id="$id" '$1==id {print $2,$3,$5,$7,$8}' "$targets")
    if [[ $mode == cold ]]; then files=(witness.pb); else files=(source.pb proof.txt discovery.bin); fi
    for file in "${files[@]}"; do
        [[ -s $dir/$file ]] || die "$name missing $file"
        cp -- "$dir/$file" "$file"
        cmp -- "$dir/$file" "$file"
        if [[ -n $root ]]; then
            sha=$(awk -v p="./${dir#"$root"/}/$file" '$2==p {print $1}' "$root/SHA256SUMS")
            pin "$file" "$sha"
        fi
        sha256sum -- "$dir/$file" "$PWD/$file" >> "$out/pins.sha256"
    done
    source=$(hash "${files[0]}")
    if [[ $mode == late ]]; then
        state=$(hash discovery.bin)
        replay .
        prior=$proof
        sha256sum -- "$PWD"/{checked.cmd,checked.json,replay/*} >> "$out/pins.sha256"
    fi
    tab "$name" "$id" "$mode" "$source" "$prior" "$state" "$low" "$high" "$target" "$obs" "$ref" "$dir" >> "$out/roster.tsv"
)
for name in "${names[@]}"; do freeze "$name"; done
mapfile -t rows < <(tail -n +2 "$out/roster.tsv")
tab name arm cpu > "$out/order.tsv"
n=0
for j in "${!modes[@]}"; do
    for i in "${!names[@]}"; do
        tab "${names[i]}" "${modes[(j+i)%${#modes[@]}]}" "${pool[n%${#pool[@]}]}" >> "$out/order.tsv"
        ((++n))
    done
done
sha256sum -- "$out"/{order,limits,roster}.tsv >> "$out/pins.sha256"
sha256sum --quiet -c "$out/pins.sha256"
cost='work certify_work improvement_work verify_work elapsed_ns peak_bytes starter_lower starter_work_limit starter_blocks starter_intrinsic'
search='status restored start_pass passes branch_percent branch_work early_attempted early_point_work early_gain_work early_gain_lower guard_work guard_added'
trace='policy count dropped feature_work action_work action_lower refit_work'
tab name case mode arm cpu work_cap lower upper gap historical_lower source_sha256 parent_proof parent_state parent_lower proof_sha256 replay_work \
    "$cost $search $trace" | tr ' ' '\t' > "$out/results.tsv"
trial() (
    local arm=$2 cpu=$3 policy=observe flags=() cap=$late
    IFS=$'\t' read -r name id mode source prior state floor bound target obs ref dir <<< "$1"
    expected_ua=$(awk -v id="$id" '$1==id {print $5}' "$targets")
    seed=$out/$name/seed
    mkdir -- "$out/$name/$arm"; cd "$out/$name/$arm"
    if [[ $mode == cold ]]; then
        cap=$work
        flags=(--source "$seed/witness.pb" --starter-work "$starter")
    else
        flags=(--resume "$seed")
    fi
    case "$arm" in
        guards) flags+=(--guards) ;;
        early) flags+=(--early-challenger) ;;
        refit|deferred|temporal) policy=$arm ;;
    esac
    echo "$name/$arm on CPU $cpu" >&2
    invoke producer certify "${flags[@]}" --probe "$policy" --branch-percent 0 --out "$PWD/run" \
        --seconds "$seconds" --work "$cap" --verify-work "$verify" --memory-mib "$memory"
    cmp -- producer.json run/RESULT.json
    replay run
    [[ $actual == "$(fields producer.json "$identity")" && $high == "$bound" ]] || die "$PWD replay mismatch"
    if [[ $mode == late ]]; then
        [[ $(fields producer.json prior_proof_sha256) == "$prior" && $low -ge $floor ]] || die "$PWD lineage mismatch"
    fi
    prices=$(fields producer.json "$cost")
    read -r total initial extra internal _ <<< "$prices"
    ((total==initial+extra && total<=cap && internal<=verify)) || die "$PWD inconsistent work"
    object producer.json discovery > discovery.json
    object discovery.json temporal > temporal.json
    info=$(fields discovery.json "$search")
    times=$(fields temporal.json "$trace")
    read -r status restored _ _ branch reserved _ <<< "$info"
    [[ $status != failed && $status != rejected && $branch == 0 && $reserved == 0 && ${times%%$'\t'*} == "$policy" &&
       ( $mode == late || $restored == false ) ]] || die "$PWD unexpected discovery"
    tab "$name" "$id" "$mode" "$arm" "$cpu" "$cap" "$low" "$high" "$((high-low))" "$target" "$source" \
        "$prior" "$state" "$floor" "$proof" "$checked" "$prices" "$info" "$times" > result.tsv
    sha256sum -- "$PWD"/{*.json,*.cmd,result.tsv,replay/*,run/*} > trial.sha256
    echo "$name/$arm replayed [$low,$high]" >&2
)
worker() {
    local cpu=$1 name arm assigned i
    if [[ $cpu != - ]]; then taskset -cp "$cpu" "$BASHPID" >/dev/null; fi
    while read -r name arm assigned; do
        [[ $assigned == "$cpu" ]] || continue
        for i in "${!names[@]}"; do
            if [[ ${names[i]} == "$name" ]]; then trial "${rows[i]}" "$arm" "$cpu" </dev/null; fi
        done
    done < "$out/order.tsv"
}
pids=() failed=0
for cpu in "${pool[@]}"; do worker "$cpu" & pids+=("$!"); done
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
((failed==0)) || die "incomplete campaign"
for name in "${names[@]}"; do
    for arm in "${modes[@]}"; do
        cat "$out/$name/$arm/result.tsv" >> "$out/results.tsv"
        cat "$out/$name/$arm/trial.sha256" >> "$out/pins.sha256"
    done
done
sha256sum -- "$out/results.tsv" >> "$out/pins.sha256"
sha256sum --quiet -c "$out/pins.sha256"
cut -f1-10 "$out/results.tsv"
