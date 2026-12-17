#!/usr/bin/env bash
# Small deterministic parser and orchestration regressions. None of the
# synthetic endpoints below are real proof claims or enter a results archive.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
reject() {
    if "$@" > "$tmp/stdout" 2> "$tmp/stderr"; then
        printf 'Unexpected success: %q ' "$@" >&2
        exit 1
    fi
}
harness=$here/benchmark-adaptive.sh
reject "$harness" --order 2
reject "$harness" --cpus 1,1
# Higher endpoint outranks rate. Equal endpoints then compare gain/work
# and finally exact pack ratios beyond binary64. Receipt owner stays put.
awk 'BEGIN {
    OFS="\t"; print "header"
    print "d1","classic","-","-",20,23,2,18,"9007199254740992","9007199254740992",0,200,1,14,0,0,0,0,0,0,0,0,"a"
    print "d1","challenger","-","-",19,23,2,10,200,1,0,15,1,14,0,0,0,0,0,0,0,0,"b"
    print "d1","early","-","-",20,23,2,19,"9007199254740993","9007199254740992",0,100,1,14,0,0,0,0,0,0,0,0,"c"
}' > "$tmp/open"
pick() { awk -v probe="${2:-0}" -f "$here/benchmark-adaptive.pick.awk" "$1" | cut -f2-4; }
[[ $(pick "$tmp/open") == $'early\tclassic\tclassic' ]]
sed 's/9007199254740993/9007199254740992/' "$tmp/open" > "$tmp/slope"
[[ $(pick "$tmp/slope") == $'classic\tearly\tclassic' ]]
sed 's/c$/a/' "$tmp/open" > "$tmp/alias"
[[ $(pick "$tmp/alias") == $'early\tchallenger\tclassic' ]]
reject pick "$tmp/open" 1
echo 'Endpoint, exact rate, price, alias and owner checks passed.'
(($#)) || exit 0
[[ ( $# == 2 || $# == 4 ) && $1 == --r6 ]] || { echo 'Usage: benchmark-adaptive.test.sh [--r6 DIR [--reuse R7/banks]]' >&2; exit 2; }
R=$(realpath -e -- "$2")
# Argument-routing fixture. Its fake "verify" reads a generated mock
# sidecar report, and has no mathematical meaning or persistent output.
cat > "$tmp/stand-in" <<'SH'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
arm=${PWD##*/}; base=${PWD%/*}; id=${base##*/}
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && $3 == "$PWD/replay" && ! -e $3/discovery.bin && ! -e $3/RESULT.json ]]
    if [[ -s mock ]]; then /bin/cat mock
    else /usr/bin/sed 's/"status":"bounded"/"status":"verified"/' run/RESULT.json; fi
    exit 0
fi
[[ $1 == certify ]]; shift
source= starter= resume= donor= cap= batch=none
while (($#)); do
    case "$1" in
        --source) source=$2 ;;
        --work) cap=$2 ;;
        --starter) starter=$2 ;;
        --resume) resume=$2 ;;
        --donor) donor=$2 ;;
        --donor-batch) batch=$2 ;;
    esac
    shift 2
done
read -r upper src obs ref < <(/usr/bin/awk -v id="$id" '$1==id{print $2,$5,$6,$7}' "$base/../plan.tsv")
lower=$((upper-1000)); p=1; transfer=0 donor_status=unused
parent_pin=; restored=false; status=verified; suffix=; batch_id=0
if [[ -n $resume ]]; then
    [[ -z $starter && -z $source ]]
    source=$resume/source.pb
    starter=resume
    parent_pin=$(/usr/bin/sha256sum < "$resume/proof.txt"); parent_pin=${parent_pin%% *}
    suffix=',"prior_proof_sha256":"'"$parent_pin"'"'
    if [[ -e $resume/discovery.bin ]]; then restored=true; fi
    if [[ $arm == probe-* ]]; then
        [[ $cap == 50 && $resume == "$base/${arm#probe-}/run" && $restored == true && -z $donor ]]
        prior=$lower
        case "$arm" in
            probe-classic) lower=$((lower+1));;
            probe-early) lower=$((lower+2));;
            probe-challenger) prior=$((prior-1)); lower=$((lower+2));;
        esac
    else
        read -r _ parent proposed _ prior _ < "$base/selection.tsv"
        lower=$prior
        [[ $cap == 200 && ${arm#*-} == "$batch" ]]
        if [[ $arm == proof-* ]]; then [[ $resume == "$base/stripped" && $restored == false ]]
        else [[ $resume == "$base/$parent/run" && $restored == true ]]; fi
        if [[ $batch != none ]]; then
            [[ $donor == "$base/transfer" && ! -e $donor/discovery.bin ]]
            /usr/bin/cmp "$donor/proof.txt" "$base/$proposed/run/proof.txt"
            transfer=1; donor_status=priced; lower=$((lower+2)); status=${FAKE_STATUS:-verified}
            if [[ $batch != adaptive ]]; then batch_id=$batch; fi
            if [[ $restored == true ]]; then lower=$((lower+1)); fi
        else [[ -z $donor ]]; fi
    fi
else
    [[ $source == "$base/input.pb" && -z $donor ]]
    if [[ $arm == baseline ]]; then
        [[ $starter == "${EXPECT_STARTER-early}" && $cap == "${EXPECT_WORK:-650}" ]]
    else [[ $cap == 100 && $starter == "$arm" ]]; fi
    if [[ $arm == challenger ]]; then lower=$((lower-1)); fi
    prior=$((lower-1)); if [[ $arm == classic ]]; then prior=$((lower-3)); fi
fi
/bin/mkdir run
/bin/cp "$source" run/source.pb
printf 'TEST FIXTURE %s\n' "$arm" > run/proof.txt
printf 'TEST STATE %s\n' "$arm" > run/discovery.bin
digest=$(/usr/bin/sha256sum < run/proof.txt); digest=${digest%% *}
if [[ ${FAKE_HASH:-0} == 1 && $transfer == 1 ]]; then digest=bad; fi
core='"starter_policy":"'"$starter"'","verified":true,"lower_available":true,"upper_available":true,"lower_bound":'"$lower"',"upper_bound":'"$upper"',"gap":'"$((upper-lower))"',"actual_ua":0,"proof_version":2,"source_sha256":"'"$src"'","proof_sha256":"'"$digest"'","observations_sha256":"'"$obs"'","reference_sha256":"'"$ref"'"'
printf '{"status":"verified",%s,"verify_work":15,"peak_bytes":16}\n' "$core" > mock
printf '{"status":"bounded",%s%s,"starter_lower":%s,"work":%s,"certify_work":30,"improvement_work":%s,"verify_work":20,"peak_bytes":23,"discovery":{"status":"%s","last_pack_n":%s,"last_pack_d":3,"last_residue":0,"restored":%s,"checkpointed":true,"donor_status":"%s","donor_work":%s,"donor_supports":%s,"donor_proposed":%s,"donor_violated":%s,"donor_added":%s,"donor_batch":%s,"donor_batches":1,"donor_refits":1,"donor_paid":1,"donor_refit_work":1,"donor_first_work":1,"donor_first_lower":1,"donor_last_lower":2},"attribution":{"extra":1}}\n' \
    "$core" "$suffix" "$prior" "$cap" "$((cap-30))" "$status" "$p" "$restored" "$donor_status" "$transfer" "$transfer" "$transfer" "$transfer" "$transfer" "$batch_id" > run/RESULT.json
/bin/cat run/RESULT.json
exit 3
SH
chmod +x "$tmp/stand-in"
args=(--binary "$tmp/stand-in" --r6 "$R" --work 100 --resume-work 200 --seconds 60 --resume-seconds 90 --branch-percent 12)
out="$tmp/order zero"
"$harness" "${args[@]}" --out "$out" --probe-work 50 --jobs 3 --cases d1
awk -F '\t' 'NF!=50 {exit 1} END{if(NR!=18)exit 1}' "$out/stages.tsv"
awk -F '\t' 'NR>1 && ($2!="probe-challenger" || $3!="probe-early" || $16!=650 || $17!=650 ||
    $24!=450 || $25!=2450 || $26!=3100) {exit 1} END{if(NR!=2)exit 1}' "$out/comparison.tsv"
awk -F '\t' 'NF!=42 || (NR>1 && ($14!=650 || $15!=650)) {exit 1}
    $2=="proof-none" && $8!="probe-early" {exit 1}
    $2=="full-adaptive" && ($25!=3 || $26!=1 || $27!=5) {exit 1}' "$out/results.tsv"
reject "$harness" "${args[@]}" --out "$out"
EXPECT_STARTER= EXPECT_WORK=300 "$harness" "${args[@]}" --out "$tmp/partial" --cases d4 \
    --states proof --batches none --baseline "$tmp/stand-in" --baseline-work 300
awk -F '\t' 'NR>1 && ($7!=300 || $8!=500) {exit 1}' "$tmp/partial/comparison.tsv"
reject "$harness" "${args[@]}" --out "$tmp/repeated" --batches adaptive,adaptive
args+=(--cases d3 --states proof --batches adaptive --no-baseline)
"$harness" "${args[@]}" --out "$tmp/reverse" --order 1
grep -q $'^d3\tclassic\tearly\tclassic\t' "$tmp/reverse/selection.tsv"
FAKE_STATUS=rejected reject "$harness" "${args[@]}" --out "$tmp/fail"
grep -q 'discovery rejected' "$tmp/stderr"
FAKE_HASH=1 reject "$harness" "${args[@]}" --out "$tmp/hash"
grep -q 'changed or missing' "$tmp/stderr"
if [[ $# == 4 ]]; then
    [[ $3 == --reuse ]]
    "$harness" --binary "$tmp/stand-in" --r6 "$R" --reuse "$4" --cases d4 --out "$tmp/reuse" \
        --resume-work 200 --states full --batches none,128 --no-baseline
    awk 'NR>1 && ($2!="early" || $3!="classic" || $18!=400) {exit 1}' "$tmp/reuse/comparison.tsv"
fi
echo 'Synthetic paired portfolios, batch and state routing, cost, replay and rejection checks passed.'
