#!/usr/bin/env bash
# Harness-only tests on the pinned R7 inputs. No solver or proof checker runs.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
[[ $# == 2 && $1 == --r7 ]] || { echo 'pass --r7 DIR' >&2; exit 1; }

cat > "$tmp/mock" <<'MOCK'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && $3 == "$PWD/replay" && ! -e $3/discovery.bin && ! -e $3/RESULT.json ]]
    if [[ -f input.json ]]; then
        /usr/bin/sed 's/"status":"bounded"/"status":"verified"/' input.json
    else
        /bin/cat mock.json
    fi
    exit 0
fi
[[ $1 == certify && $2 == --resume && $4 == --out && $5 == "$PWD/run" ]]
arm=${PWD##*/} parent=$3 mode=full policy=resume restored=true
id=${parent%/*}; id=${id##*/}
read -r _ _ lo hi _ _ _ _ _ obs ref src prior _ < <(/usr/bin/awk -v id="$id" '$1==id' ../../plan.tsv)
shift 5
[[ $1 == --work && $3 == --seconds && $5 == --verify-work && $7 == --memory-mib ]]
case $arm in
    control) [[ $# == 8 && $2 == 800 && $4 == 800 && $6 == 8000 ]] ;;
    race) [[ $# == 9 && $9 == --restart-race && $2 == 800 && $4 == 800 && $6 == 8000 ]]; policy=restart-race ;;
    *) [[ $2 == 100 && $4 == 100 && $6 == 1000 && $9 == --restore && ${10} == "$arm" && ${11} == --pilot-rounds && ${12} == 2 ]]
       mode=$arm
       if [[ $mode == proof ]]; then restored=false; fi ;;
esac
/bin/mkdir run
/bin/cp "$parent/source.pb" run
echo "$arm" > run/proof.txt
read -r digest _ < <(/usr/bin/sha256sum run/proof.txt)
work=50 verify=20 lower=$((lo+2)) race=
details() {
    printf '"restored":%s,"passes":2,"first_round_work":20,"first_round_lower":%s,"second_round_work":40,"second_round_lower":%s' "$1" "$(($2+1))" "$(($2+2))"
}
if [[ $arm == race ]]; then
    race='"restart_race":{"recipient":"basis","published":"resume","pilot_rounds":2,"work_limit":800,"verify_work_limit":8000,"seconds":800'
    work=250 verify=100 lower=$((lo+4)) remaining=600 remaining_v=7920
    limit=100 vlimit=1000 start=$lo previous=$prior
    for stage in proof rows basis full resume; do
        recovered=true
        if [[ $stage == proof ]]; then recovered=false; fi
        if [[ $stage == rows && -n ${FAILED_ROWS:-} ]]; then
            work=300 verify=1080 remaining=550 remaining_v=6940
            race+=',"rows":{"attempted":true,"verified":false,"charged_full":true,"work_limit":100,"verify_work_limit":1000,"work":100,"verify_work":1000,"certify_work":100,"improvement_work":0}'
            continue
        fi
        read -r stage_sha _ < <(echo "$stage" | /usr/bin/sha256sum)
        if [[ $stage == basis ]]; then winner=$stage_sha; fi
        if [[ $stage == resume ]]; then
            limit=$remaining vlimit=$remaining_v start=$((lo+2)) previous=$winner stage_sha=$digest
            if [[ -n ${BAD_PARENT:-} ]]; then previous=$prior; fi
        fi
        race+=',"'"$stage"'":{"attempted":true,"verified":true,"charged_full":false,"work_limit":'$limit',"verify_work_limit":'$vlimit',"work":50,"verify_work":20,"certify_work":5,"improvement_work":45,"lower_bound":'$((start+2))',"upper_bound":'$hi',"proof_sha256":"'$stage_sha'","prior_proof_sha256":"'$previous'","starter_lower":'$start',"status":"verified","projected_next_work":50,'$(details "$recovered" "$start")'}'
    done
    race+='},'
    if [[ -n ${BAD_LEDGER:-} ]]; then work=249; fi
fi
core='"verified":true,"lower_available":true,"upper_available":true,"lower_bound":'$lower',"upper_bound":'$hi',"gap":'$((hi-lower))',"actual_ua":0,"proof_version":5,"source_sha256":"'$src'","proof_sha256":"'$digest'","observations_sha256":"'$obs'","reference_sha256":"'$ref'"'
echo '{"status":"verified","verify_work":10,'"$core"'}' > mock.json
echo '{"status":"bounded",'"$core"',"starter_policy":"'$policy'","prior_proof_sha256":"'$prior'","starter_lower":'$lo',"work":'$work',"certify_work":5,"improvement_work":'$((work-5))',"verify_work":'$verify',"peak_bytes":100,'"$race"'"discovery":{"restore_policy":"'$mode'","checkpointed":false,"status":"verified",'$(details "$restored" "$lo")'}}' > run/RESULT.json
/bin/cat run/RESULT.json
if [[ -n ${BAD_HASH:-} ]]; then echo wrong >> run/proof.txt; fi
exit 3
MOCK
chmod +x "$tmp/mock"
cmd=("$here/benchmark-restarts.sh" --binary "$tmp/mock" --r7 "$2" --work 800 --seconds 800 --verify-work 8000 --jobs 3)
"${cmd[@]}" --out "$tmp/out"
sha256sum --quiet -c "$tmp/out"/{pins,trials,outputs}.sha256
awk -F '\t' 'NF!=39 || ($2=="race" && ($14!=250 || $16!=100 || $21!=200 || $22!=80 || $23!="basis" || $32!=40)) {exit 1} END{if(NR!=19)exit 1}' "$tmp/out/results.tsv"
awk -F '\t' 'NF!=19{exit 1} END{if(NR!=16)exit 1}' "$tmp/out/race.tsv"
awk -F '\t' 'NR>1 && ($10!=2 || $13!=500){exit 1} END{if(NR!=4)exit 1}' "$tmp/out/comparison.tsv"
if BAD_LEDGER=1 "${cmd[@]}" --cases d4 --arms race --out "$tmp/bad1" 2>"$tmp/error"; then exit 1; fi
grep -q 'race ledger disagrees' "$tmp/error"
if BAD_HASH=1 "${cmd[@]}" --cases d4 --arms proof --out "$tmp/bad2" 2>"$tmp/error"; then exit 1; fi
grep -q 'changed or missing file run/proof.txt' "$tmp/error"
if BAD_PARENT=1 "${cmd[@]}" --cases d4 --arms race --out "$tmp/bad3" 2>"$tmp/error"; then exit 1; fi
grep -q 'continuation parent mismatch' "$tmp/error"
FAILED_ROWS=1 "${cmd[@]}" --cases d3 --arms control,race --jobs 2 --out "$tmp/failure"
awk -F '\t' 'NF!=19 || ($2=="rows" && ($4!="false" || $7!=100 || $8!=1000 || $9!="-")) {exit 1} END{if(NR!=6)exit 1}' "$tmp/failure/race.tsv"
awk -F '\t' '$2=="race" && ($14!=300 || $16!=1080 || $21!=250 || $22!=1060) {exit 1} END{if(NR!=3)exit 1}' "$tmp/failure/results.tsv"
echo 'restart harness tests passed'
