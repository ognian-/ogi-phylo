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
harness=$here/benchmark-banks.sh
reject "$harness" --order 2
reject "$harness" --cpus 1,1
reject "$harness" --work 0
# A sibling object and an escaped quote in a diagnostic cannot change
# the requested status or the numeric price fields.
cat > "$tmp/report" <<'JSON'
{"status":"bounded","discovery":{"status":"limited","diagnostic":"a \"b\"} c","last_pack_d":7},"later":{"status":"failed","last_pack_d":9}}
JSON
awk -v name=discovery -f "$here/benchmark-banks.object.awk" "$tmp/report" > "$tmp/object"
[[ $(awk -v keys='status last_pack_d' -f "$here/bench-json.awk" "$tmp/object") == $'limited\t7' ]]
# Last rational prices can differ by less than a binary64 ulp.
awk 'BEGIN {
    OFS="\t"; print "header"
    print "d1","classic","-","-",20,23,2,18,"9007199254740992","9007199254740992",0,15,1,14,0,0,0,0,0,0,0,0,"a"
    print "d1","challenger","-","-",19,23,2,10,200,1,0,15,1,14,0,0,0,0,0,0,0,0,"b"
    print "d1","early","-","-",20,23,2,19,"9007199254740993","9007199254740992",0,15,1,14,0,0,0,0,0,0,0,0,"c"
}' > "$tmp/open"
pick() { awk -f "$here/benchmark-banks.pick.awk" "$1" | cut -f2-4; }
[[ $(pick "$tmp/open") == $'early\tclassic\tclassic' ]]
sed 's/9007199254740993/9007199254740992/' "$tmp/open" > "$tmp/slope"
[[ $(pick "$tmp/slope") == $'classic\tearly\tclassic' ]]
sed 's/c$/a/' "$tmp/open" > "$tmp/alias"
[[ $(pick "$tmp/alias") == $'early\tchallenger\tclassic' ]]
sed '$d' "$tmp/open" > "$tmp/incomplete"
reject pick "$tmp/incomplete"
echo 'Object extraction, rational prices, slope, tie ownership and alias checks passed.'
(( $# )) || exit 0
[[ $# == 2 && $1 == --r6 ]] || { echo 'Usage: benchmark-banks.test.sh [--r6 DIR]' >&2; exit 2; }
R=$(realpath -e -- "$2")
# A stand-in tests argument routing, resets, donor accounting and external
# rejection without spending an actual d-series search budget.
cat > "$tmp/stand-in" <<'SH'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && -s $3/mock-check ]]
    /bin/cat "$3/mock-check"
    exit 0
fi
[[ $1 == certify ]]; shift
arm=${PWD##*/}; base=${PWD%/*}; id=${base##*/}
source= starter= resume= donor= cap= branch=
while (($#)); do
    case "$1" in
        --source) source=$2 ;;
        --work) cap=$2 ;;
        --starter) starter=$2 ;;
        --resume) resume=$2 ;;
        --donor) donor=$2 ;;
        --branch-percent) branch=$2 ;;
    esac
    shift 2
done
read -r upper src obs ref < <(/usr/bin/awk -v id="$id" '$1==id{print $2,$5,$6,$7}' "$base/../plan.tsv")
lower=$((upper-1000)); p=1; transfer=0 donor_status=unused
parent_pin=; restored=false; status=verified; suffix=
case "$arm" in
    classic|early|challenger)
        [[ $source == "$base/input.pb" && $starter == "$arm" && -z $resume ]]
        if [[ $arm == early ]]; then p=2; fi
        if [[ $arm == challenger ]]; then lower=$((lower-1)); fi ;;
    old) [[ -n $source && -z $starter && -z $resume && -z $branch ]]; lower=$((lower-4)) ;;
    independent|exchange|baseline)
        [[ -z $starter && -z $source && $cap == 200 ]]
        if [[ $arm == baseline ]]; then
            [[ $resume == "$base/old/run" && -z $branch ]]; lower=$((lower-3))
        else [[ $resume == "$base/early/run" ]]; fi
        if [[ $arm == exchange ]]; then
            [[ $donor == "$base/classic/run" ]]
            transfer=1; donor_status=priced; lower=$((lower+2)); status=${FAKE_STATUS:-verified}
        fi
        parent_pin=$(/usr/bin/sha256sum < "$resume/proof.txt"); parent_pin=${parent_pin%% *}
        suffix=',"prior_proof_sha256":"'"$parent_pin"'"'
        source=$resume/source.pb; restored=true; starter=resume ;;
    *) exit 2 ;;
esac
if [[ $arm != exchange ]]; then [[ -z $donor ]]; fi
if [[ -z $resume ]]; then [[ $cap == 100 ]]; fi
/bin/mkdir run
/bin/cp "$source" run/source.pb
printf 'TEST FIXTURE %s\n' "$arm" > run/proof.txt
printf 'TEST STATE %s\n' "$arm" > run/discovery.bin
digest=$(/usr/bin/sha256sum < run/proof.txt); digest=${digest%% *}
if [[ ${FAKE_HASH:-0} == 1 && $arm == exchange ]]; then digest=bad; fi
core='"starter_policy":"'"$starter"'","verified":true,"lower_available":true,"upper_available":true,"lower_bound":'"$lower"',"upper_bound":'"$upper"',"gap":'"$((upper-lower))"',"actual_ua":0,"proof_version":2,"source_sha256":"'"$src"'","proof_sha256":"'"$digest"'","observations_sha256":"'"$obs"'","reference_sha256":"'"$ref"'"'
printf '{"status":"verified",%s,"verify_work":15,"peak_bytes":16}\n' "$core" > run/mock-check
printf '{"status":"bounded",%s%s,"starter_lower":%s,"work":%s,"certify_work":30,"improvement_work":%s,"verify_work":20,"peak_bytes":23,"discovery":{"status":"%s","last_pack_n":%s,"last_pack_d":3,"last_residue":0,"restored":%s,"checkpointed":true,"donor_status":"%s","donor_work":%s,"donor_supports":%s,"donor_proposed":%s,"donor_violated":%s,"donor_added":%s},"attribution":{"extra":1}}\n' \
    "$core" "$suffix" "$((lower-1))" "$cap" "$((cap-30))" "$status" "$p" "$restored" "$donor_status" "$transfer" "$transfer" "$transfer" "$transfer" "$transfer" > run/RESULT.json
/bin/cat run/RESULT.json
exit 3
SH
chmod +x "$tmp/stand-in"
args=(--binary "$tmp/stand-in" --r6 "$R" --work 100 --resume-work 200 --seconds 60 --resume-seconds 90 --branch-percent 12)
out="$tmp/order zero"
"$harness" "${args[@]}" --baseline "$tmp/stand-in" --out "$out" --jobs 3
awk -F '\t' 'NF!=37 {exit 1} END{if(NR!=22)exit 1}' "$out/stages.tsv"
awk -F '\t' 'NR>1 && ($2!="early" || $3!="classic" || $7!=2 || $12!="exchange" || $19!=1 ||
    $20!=500 || $21!=500 || $22!=300 || $23!=700) {exit 1} END{if(NR!=4)exit 1}' "$out/comparison.tsv"
awk -F '\t' '$2=="independent" && $8!="classic"{exit 1}' "$out/results.tsv"
reject "$harness" "${args[@]}" --out "$out"
reject "$harness" "${args[@]}" --out "$tmp/duplicate" --cases d1,d1
"$harness" "${args[@]}" --out "$tmp/reverse" --order 1 --cases d1
cmp "$out/d1/selection.tsv" "$tmp/reverse/d1/selection.tsv"
grep -q $'^continuation\t0\t-\td1\texchange$' "$tmp/reverse/order.tsv"
FAKE_STATUS=failed reject "$harness" "${args[@]}" --out "$tmp/fail" --cases d1
grep -q 'discovery failed' "$tmp/stderr"
FAKE_HASH=1 reject "$harness" "${args[@]}" --out "$tmp/hash" --cases d1
grep -q 'changed or missing' "$tmp/stderr"
echo 'Synthetic paired scheduling, attribution, budget, state and rejection checks passed.'
