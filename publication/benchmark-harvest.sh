#!/usr/bin/env bash
# Collect full assignment hints without giving them any proof credit.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
die() { echo "benchmark-harvest: $*" >&2; exit 1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
object() { awk -v name="$2" -f "$here/benchmark-banks.object.awk" "$1"; }
hash() { sha256sum < "$1" | cut -d' ' -f1; }
pin() { [[ -s $1 && $(hash "$1") == "$2" ]] || die "changed or missing $1"; }
binary= main= out= cpus=-
while (($#)); do
    case "$1" in
        -h|--help) echo "usage: $0 --binary FILE --main ACTIVATION_MAIN --out NEW_DIR [--cpus 1,3]"; exit 0 ;;
    esac
    (($#>=2)) && [[ -n $2 ]] || die "missing value for $1"
    case "$1" in
        --binary) binary=$(realpath -e -- "$2") ;;
        --main) main=$(realpath -e -- "$2") ;;
        --out) out=$(realpath -m -- "$2") ;;
        --cpus) cpus=$2 ;;
        *) die "unknown option $1" ;;
    esac
    shift 2
done
[[ -x $binary && -f $binary && -s $main/roster.tsv && -n $main && -n $out ]] || die 'supply --binary, --main and --out'
[[ $cpus == - || $cpus =~ ^(0|[1-9][0-9]*)(,(0|[1-9][0-9]*))*$ ]] || die 'invalid CPUs'
[[ -z $(tr , '\n' <<< "$cpus" | sort | uniq -d) ]] || die 'duplicate CPUs'
IFS=, read -ra pool <<< "$cpus"
mkdir -- "$out"
targets=$here/../docs/atg/horizons_intervals.tsv
pin "$targets" 0e38dba287afdbfabe5fc7884c307d49fd1e2afd9be4b44978b22128e4a0e121
sha256sum -- "$binary" "$here"/{benchmark-harvest.sh,bench-json.awk,benchmark-banks.object.awk} "$targets" > "$out/inputs.sha256"
# The main manifest grows during a campaign. Use its already frozen
# preflight entries only, never depend on an in-progress results file.
check_input() {
    local digest
    digest=$(awk -v path="$1" 'substr($0,67)==path{print $1; ++n} END{if(n!=1)exit 1}' "$main/pins.sha256") ||
        die "missing main pin for $1"
    pin "$1" "$digest"
    sha256sum -- "$1" >> "$out/inputs.sha256"
}
check_input "$main/roster.tsv"
check_input "$main/limits.tsv"
read -r _ _ work late starter seconds verify memory < <(sed -n '2p' "$main/limits.tsv")
[[ $work == 96000000000 && $late == "$work" && $starter == 2400000000 &&
   $seconds == 3600 && $verify == 120000000000 && $memory == 4096 ]] || die "unexpected main caps"
cp -- "$main/limits.tsv" "$out/limits.tsv"
old=(cold10 control7 control7b)
new=(held10 held7 held7b)
tab name parent case cpu mode source_sha256 parent_proof parent_state parent_lower upper observations_sha256 reference_sha256 > "$out/plan.tsv"
for i in 0 1 2; do
    parent=${old[i]} name=${new[i]} cpu=${pool[i%${#pool[@]}]}
    record=$(awk -F '\t' -v p="$parent" '$1==p && NF==12{print; ++n} END{if(n!=1)exit 1}' "$main/roster.tsv") ||
        die "missing main parent $parent"
    IFS=$'\t' read -r _ id mode source prior state floor upper historic obs ref path <<< "$record"
    [[ $(awk -v d="$id" '$1==d{print $2,$3,$5,$7,$8}' "$targets") == "$historic $upper 0 $obs $ref" ]] ||
        die "$parent identity mismatch"
    seed=$out/$name/seed
    mkdir -p -- "$seed"
    if [[ $i == 0 ]]; then
        [[ $mode == cold && $id == d10 && $floor == - && $state == - && $prior == - &&
           $source == 8119df47786d2768eb7de5e3050143c7f0d42d65d01a3340a751ec418658ef2e ]] || die 'wrong R5 literal'
        files=(witness.pb)
    else
        [[ $mode == late && $id == d7 && $floor == 4245 &&
           $source == 4e77fbec019e801306ee8898da8e7259ba3a6c9ab77b7cef52c7a8ce950b347f &&
           $prior == 07872bc7b99f1c88d7de8afd8243d9582634c1178172e621f0e1379c5738d7c6 &&
           ( ( $i == 1 && $state == 58359679ceb8bece4a5f8a05afbb39669019c11ca68c6dacc5de5448ebc4bc83 ) ||
            ( $i == 2 && $state == 9729a6c6754588b02f4e1d539e613c4d78a07c258d6b053bc25dfd890458ba42 ) ) ]] || die "wrong R7 $parent"
        files=(source.pb proof.txt discovery.bin)
    fi
    for f in "${files[@]}"; do
        original=$main/$parent/seed/$f
        check_input "$original"
        cp -- "$original" "$seed/$f"
        cmp -- "$original" "$seed/$f"
        sha256sum -- "$seed/$f" >> "$out/inputs.sha256"
    done
    pin "$seed/${files[0]}" "$source"
    if [[ $mode == late ]]; then
        pin "$seed/proof.txt" "$prior"
        pin "$seed/discovery.bin" "$state"
    fi
    tab "$name" "$parent" "$id" "$cpu" "$mode" "$source" "$prior" "$state" "$floor" "$upper" "$obs" "$ref" >> "$out/plan.tsv"
done
sha256sum -- "$out"/{plan,limits}.tsv >> "$out/inputs.sha256"
sha256sum --quiet -c "$out/inputs.sha256"
identity='verified lower_available upper_available ua_available globally_optimal lower_bound upper_bound actual_ua gap proof_version source_sha256 proof_sha256 observations_sha256 reference_sha256'
cost='work certify_work improvement_work verify_work elapsed_ns peak_bytes starter_lower starter_work_limit'
metrics='status restored start_pass passes checkpointed snapshot_pass state_rows state_work early_attempted early_limited early_proved early_pass early_target early_work early_nodes early_repairs early_violations early_point_work early_point_ns early_added branch_percent branch_work'
invoke() {
    local tag=$1
    shift
    printf '%q ' PATH=/nonexistent "$binary" "$@" > "$tag.cmd"
    printf '\n' >> "$tag.cmd"
    rc=0
    PATH=/nonexistent "$binary" "$@" > "$tag.json" 2> "$tag.stderr" || rc=$?
    [[ $rc == 0 || ($tag == producer && $rc == 3) ]] || die "$PWD/$tag failed ($rc)"
}
replay() {
    local tag=$1 dir=$2 ok a b c ua gap version raw o r
    mkdir -- "$tag"
    cp -- "$dir"/{source.pb,proof.txt} "$tag/"
    invoke "$tag" verify --certificate "$PWD/$tag" --verify-work "$verify" --seconds "$seconds" --memory-mib "$memory"
    actual=$(fields "$tag.json" "$identity")
    read -r ok a b c optimal low high ua gap version raw proof o r <<< "$actual"
    [[ $ok == true && $a == true && $b == true && $c == true && $o == "$obs" && $r == "$ref" &&
       $raw == "$source" && $ua == 0 && $high == "$upper" && $(fields "$tag.json" status) == verified ]] ||
       die "$PWD/$tag identity mismatch"
    pin "$tag/proof.txt" "$proof"; pin "$tag/source.pb" "$source"
    cmp -- "$dir/proof.txt" "$tag/proof.txt"; cmp -- "$dir/source.pb" "$tag/source.pb"
    checked=$(fields "$tag.json" verify_work)
    ((low<=high && gap==high-low && checked<=verify)) || die "$PWD/$tag invalid interval or verification charge"
    [[ $optimal == true && $gap == 0 || $optimal == false && $gap != 0 ]] || die "$PWD/$tag bad closure"
}
hex32() { od -An -v -tx1 -j "$2" -N32 "$1" | tr -d '[:space:]'; }
# L3DISC02 guard against a previous snapshot from the same pass. Restore
# still needs to replay the recipes and check the point against every row.
wire() {
    local f=run/discovery.bin size h end offset width
    size=$(stat -c %s "$f")
    ((size>=368 && size<=64*1024*1024)) || die "$name invalid state size"
    [[ $(hex32 "$f" 8) == "$obs" && $(hex32 "$f" 40) == "$ref" &&
       $(head -c -32 "$f" | sha256sum | cut -d' ' -f1) == "$(hex32 "$f" "$((size-32))")" ]] ||
        die "$name state identity or digest mismatch"
    bank=$(hex32 "$f" 72)
    read -ra h < <(od --endian=little -An -v -tu8 -w192 -j104 -N192 "$f")
    # Word 21 (offset 272) is the point count, word 22 the full flag.
    columns=${h[2]} points=${h[21]} full=${h[22]}
    read -r live < <(od --endian=little -An -v -tu8 -j"$((size-40))" -N8 "$f")
    ((h[5]==snapshot_pass && h[12]+h[14]==state_rows && h[1]>0 && columns>=h[1])) ||
        die "$name state shape or pass mismatch"
    if ((points!=1 || full!=1 || live!=1)); then reason=not-saved; return; fi
    offset=$((296+24*h[12]+16*h[13]+16*h[14]+16*h[15]+24*h[16]+h[17]+16*h[18]+8*h[1]*h[19]))
    width=$((4*columns))
    end=$((offset+width+h[23]+72))
    ((offset>=296 && width>0 && end==size)) || die "$name bad point layout"
    point=$(dd if="$f" status=none iflag=skip_bytes,count_bytes bs=65536 skip="$offset" count="$width" |
        sha256sum | cut -d' ' -f1)
}
tab name case reason lower upper parent parent_lower parent_replay_work replay_work proof_sha256 state_sha256 \
    bank_sha256 columns points full live point_sha256 "$cost $metrics" | tr ' ' '\t' > "$out/results.tsv"
trial() (
    IFS=$'\t' read -r name parent id cpu mode source prior state floor upper obs ref <<< "$1"
    cd "$out/$name"
    echo "$name from $parent on CPU $cpu" >&2
    seed_check=0
    args=(--source "$PWD/seed/witness.pb" --starter-work "$starter")
    if [[ $mode == late ]]; then
        replay parent seed
        [[ $proof == "$prior" && $low == "$floor" ]] || die "$name seed mismatch"
        seed_check=$checked
        args=(--resume "$PWD/seed")
    fi
    invoke producer certify "${args[@]}" --probe harvest --branch-percent 0 --out "$PWD/run" \
        --seconds "$seconds" --work "$work" --verify-work "$verify" --memory-mib "$memory"
    producer_code=$rc
    cmp -- producer.json run/RESULT.json
    replay checked run
    [[ $actual == "$(fields producer.json "$identity")" ]] || die "$name replay mismatch"
    [[ ($producer_code == 0 && $low == "$high") || ($producer_code == 3 && $low != "$high") ]] ||
        die "$name inconsistent status"
    prices=$(fields producer.json "$cost")
    read -r total initial extra internal _ _ starter_lb starter_limit <<< "$prices"
    ((total==initial+extra && total<=work && internal<=verify && low>=starter_lb)) || die "$name bad work"
    if [[ $mode == late ]]; then
        [[ $(fields producer.json prior_proof_sha256) == "$prior" && $starter_lb == "$floor" ]] ||
            die "$name ancestry mismatch"
    else
        [[ $starter_limit == "$starter" ]] || die "$name bad starter"
    fi
    object producer.json discovery > discovery.json
    object discovery.json temporal > temporal.json
    stats=$(fields discovery.json "$metrics")
    read -r status restored _ _ checkpointed snapshot_pass state_rows _ attempted _ proved early_pass _ _ _ _ _ \
        early_point_work _ added branch reserved <<< "$stats"
    [[ $status != failed && $status != rejected && $branch == 0 && $reserved == 0 && $added == 0 &&
       $early_point_work -le $extra && $(fields temporal.json policy) == harvest &&
       ( $mode == late || $restored == false ) ]] || die "$name unexpected discovery"
    reason=ready digest=- bank=- columns=- points=- full=- live=- point=-
    if [[ -s run/discovery.bin ]]; then digest=$(hash run/discovery.bin); fi
    if [[ $mode == late && $restored != true ]]; then reason=unrestored
    elif [[ $optimal == true ]]; then reason=closed
    elif [[ $attempted != true ]]; then reason=no-trigger
    elif [[ $proved == true ]]; then reason=proved
    elif ((early_point_work==0)); then reason=no-survivor
    elif [[ $checkpointed != true || $snapshot_pass != "$early_pass" || $digest == - ||
            $(head -c8 run/discovery.bin) != L3DISC02 ]]; then reason=not-saved
    else wire
    fi
    : > eligible.tsv
    if [[ $reason == ready ]]; then tab "$name" "$id" "$PWD/run" > eligible.tsv; fi
    tab "$name" "$id" "$reason" "$low" "$high" "$parent" "$floor" "$seed_check" "$checked" "$proof" "$digest" \
        "$bank" "$columns" "$points" "$full" "$live" "$point" "$prices" "$stats" > result.tsv
    if [[ $mode == late ]]; then sha256sum -- "$PWD"/parent/* > trial.sha256; else : > trial.sha256; fi
    sha256sum -- "$PWD"/{*.json,*.cmd,*.stderr,*.tsv,run/*,checked/*} >> trial.sha256
    echo "$name replayed [$low,$high] $reason" >&2
)
worker() {
    local cpu=$1 n p id assigned line
    if [[ $cpu != - ]]; then taskset -cp "$cpu" "$BASHPID" >/dev/null; fi
    while IFS= read -r line; do
        IFS=$'\t' read -r n p id assigned _ <<< "$line"
        if [[ $assigned == "$cpu" ]]; then trial "$line" </dev/null; fi
    done < "$out/plan.tsv"
}
pids=() failed=0
for cpu in "${pool[@]}"; do worker "$cpu" & pids+=("$!"); done
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
((failed==0)) || die "incomplete campaign"
cp -- "$out/inputs.sha256" "$out/pins.sha256"
for name in "${new[@]}"; do
    cat "$out/$name/result.tsv" >> "$out/results.tsv"
    sha256sum -- "$out/$name/trial.sha256" >> "$out/pins.sha256"
    cat "$out/$name/trial.sha256" >> "$out/pins.sha256"
done
sha256sum -- "$out"/{inputs.sha256,results.tsv} >> "$out/pins.sha256"
sha256sum --quiet -c "$out/pins.sha256"
{ tab name case path; cat "$out"/{held10,held7,held7b}/eligible.tsv; } > "$out/parents.tsv"
tail -n +2 "$out/parents.tsv" | cut -f1 | paste -sd, - > "$out/inputs.txt"
sha256sum -- "$out"/{parents.tsv,inputs.txt} >> "$out/pins.sha256"
sha256sum --quiet -c "$out/pins.sha256"
cut -f1-9 "$out/results.tsv"
