#!/usr/bin/env bash
# Synthetic adaptive trials and a verifier stand-in. No production binary.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
[[ $# == 4 && $1 == --r7 && $3 == --r9 ]] || { echo 'pass --r7 DIR --r9 DIR' >&2; exit 1; }

cat > "$tmp/mock" <<'MOCK'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && $3 == "$PWD/replay" && ! -e $3/discovery.bin && ! -e $3/RESULT.json ]]
    file=certify.json
    if [[ -f input.json ]]; then file=input.json; fi
    /usr/bin/sed 's/"status":"bounded"/"status":"verified"/' "$file"
    exit 0
fi
[[ $1 == certify && $2 == --resume && $4 == --out && $5 == "$PWD/run" ]]
arm=${PWD##*/} parent=$3 id=${3%/*}
id=${id##*/}
shift 5
[[ $1 == --work && $2 == 128000000000 && $3 == --seconds && $4 == 4800 &&
   $5 == --verify-work && $6 == 120000000000 && $7 == --memory-mib && $8 == 4096 ]]
read -r _ _ lo hi _ _ _ _ _ obs ref src prior _ < <(/usr/bin/awk -v id="$id" '$1==id' ../../plan.tsv)
/bin/mkdir run
/bin/cp "$parent"/{source.pb,proof.txt} run/
core=$(/usr/bin/sed 's/,"work":.*//' ../input.json)
mode=full policy=resume passes=6 work=120 verify=50 race=
case $arm in
    control) [[ $# == 8 ]] ;;
    rows) [[ $# == 10 && $9 == --restore && ${10} == rows ]]; mode=rows ;;
    adaptive)
        [[ $# == 9 && $9 == --adaptive-restart ]]
        policy=adaptive-restart work=200 verify=80
        donor=proof reason=competitive
        if [[ $id == d1 ]]; then donor=none reason=insufficient-gain work=150 verify=60; fi
        race='"restart_race":{"recipient":"full","published":"resume","extra_parent":"'$donor'","extra_reason":"'$reason'","pilot_rounds":2,"work_limit":128000000000,"verify_work_limit":120000000000,"seconds":4800'
        for stage in full proof extra resume; do
            if [[ $stage == extra && $donor == none ]]; then
                race+=',"extra":{"attempted":false,"verified":false,"charged_full":false,"work_limit":0,"verify_work_limit":0,"seconds":0,"work":0,"verify_work":0,"certify_work":0,"improvement_work":0}'
                continue
            fi
            rounds=2 warm=true old=$prior cap=16000000000 vcap=15000000000 seconds=600
            case $stage in
                full) cap=64000000000 vcap=60000000000 seconds=2400 ;;
                proof) warm=false ;;
                extra) rounds=1; if [[ -n ${BAD_PARENT:-} ]]; then old=wrong; fi ;;
                resume) rounds=4 cap=$((128000000000-work+50)) vcap=$((120000000000-verify+20)) seconds=4200 ;;
            esac
            race+=',"'"$stage"'":{"attempted":true,"verified":true,"charged_full":false,"work_limit":'$cap',"verify_work_limit":'$vcap',"seconds":'$seconds',"work":50,"verify_work":20,"certify_work":5,"improvement_work":45,"lower_bound":'$lo',"upper_bound":'$hi',"proof_sha256":"'$prior'","prior_proof_sha256":"'$old'","starter_lower":'$lo',"status":"unchanged","projected_next_work":30,"passes":'$rounds',"restored":'$warm',"first_round_work":20,"first_round_lower":'$lo',"second_round_work":40,"second_round_lower":'$lo',"restore_fit_work":5,"first_pack_n":1,"first_pack_d":2,"second_pack_n":3,"second_pack_d":4,"charge_rising":true,"checkpointed":true,"start_pass":1,"projected_gain":1}'
        done
        race+='},'
        if [[ -n ${BAD_COST:-} ]]; then work=$((work-1)); fi ;;
    *) exit 2 ;;
esac
echo "$core"',"starter_policy":"'$policy'","prior_proof_sha256":"'$prior'","starter_lower":'$lo',"work":'$work',"certify_work":5,"improvement_work":'$((work-5))',"verify_work":'$verify',"peak_bytes":100,'"$race"'"discovery":{"restore_policy":"'$mode'","pilot_rounds":0,"checkpointed":false,"status":"unchanged","passes":'$passes',"restored":true,"first_round_work":20,"first_round_lower":'$lo',"second_round_work":40,"second_round_lower":'$lo'}}' > run/RESULT.json
/bin/cat run/RESULT.json
exit 3
MOCK
chmod +x "$tmp/mock"
cmd=("$here/benchmark-adaptive-restarts.sh" --binary "$tmp/mock" --r7 "$2" --jobs 3)
"${cmd[@]}" --out "$tmp/out" --r9 "$4"
sha256sum --quiet -c "$tmp/out"/{pins,trials,outputs}.sha256
awk -F '\t' 'NF!=43 || ($2=="rows" && ($29!=6 || $25!="rows" || $13!=128000000000)) ||
    ($1=="d3" && ($40!=7917 || ($2=="control" && ($42!="confirm-d3/d3/control" || $41!=0)))) ||
    ($2=="adaptive" && $21!=($1=="d1"?100:150)) {exit 1} END{if(NR!=13)exit 1}' "$tmp/out/results.tsv"
awk -F '\t' 'NF!=32 || ($2=="extra" && $3!=($1=="d1"?"false":"true")) {exit 1} END{if(NR!=13)exit 1}' "$tmp/out/adaptive.tsv"
awk -F '\t' 'NR>1 && ($13!=($1=="d1"?270:320) || $14<1000000000){exit 1} END{if(NR!=4)exit 1}' "$tmp/out/comparison.tsv"
"${cmd[@]}" --out "$tmp/fresh" --cases d4 --arms control,rows
if BAD_COST=1 "${cmd[@]}" --cases d4 --arms adaptive --out "$tmp/cost" 2>"$tmp/error"; then exit 1; fi
grep -q 'race ledger disagrees' "$tmp/error"
if BAD_PARENT=1 "${cmd[@]}" --cases d3 --arms adaptive --out "$tmp/parent" 2>"$tmp/error"; then exit 1; fi
grep -q 'invalid pilot' "$tmp/error"
if "${cmd[@]}" --cases d1 --arms race --r9 "$4" --work 800 --out "$tmp/caps" 2>"$tmp/error"; then exit 1; fi
grep -q 'R9 production caps differ' "$tmp/error"
echo 'adaptive restart harness tests passed'
