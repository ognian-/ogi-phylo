#!/usr/bin/env bash
# Synthetic reports, including censored fits. No native solver or verifier.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
[[ $# == 4 && $1 == --r7 && $3 == --r10 ]] || { echo 'pass --r7 DIR --r10 DIR' >&2; exit 1; }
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
[[ $1 == --work && $2 == 128000000000 && $3 == --verify-work && $4 == 120000000000 &&
   $5 == --memory-mib && $6 == 4096 && $7 == --seconds && $8 == 4800 ]]
read -r _ _ lo hi _ _ _ _ _ obs ref src prior _ < <(/usr/bin/awk -v id="$id" '$1==id' ../../r10-plan.tsv)
/bin/mkdir run
/bin/cp "$parent"/{source.pb,proof.txt} run/
core=$(/usr/bin/sed 's/,"work":.*//' ../input.json)
mode=full policy=resume work=50 verify=20 race= root=
if [[ $arm == integral ]]; then
    [[ $# == 11 && $9 == --restore && ${10} == rows && ${11} == --root-integral ]]
    mode=rows
    root='"root_attempted":true,"root_proved":false,"root_target":'$lo',"root_work":9,"root_pivots":3,"root_nodes":1,"root_pass":1,'
else
    [[ $# == 10 && $9 == --completion-restart && ${10} == "$arm" ]]
    policy=completion-$arm work=150 verify=60 live=false owner=resume
    if [[ $arm == keep ]]; then live=true owner=full work=100 verify=40; fi
    race='"restart_race":{"recipient":"full","published":"'$owner'","decision":"full-tie","kept_live":'$live',"delay_work":50,"delay_verify_work":20,"delay_ns":55,"pilot_rounds":1,"work_limit":128000000000,"verify_work_limit":120000000000,"seconds":4800'
    for stage in rows full resume; do
        if [[ $stage == resume && $live == true ]]; then
            race+=',"resume":{"attempted":false,"verified":false,"charged_full":false,"work_limit":0,"verify_work_limit":0,"seconds":0,"elapsed_ns":0,"work":0,"verify_work":0,"certify_work":0,"improvement_work":0}'
            continue
        fi
        sp=1 old=$prior first=20 passes=1 last=$lo censored=false projected=30 fits=true
        case $stage in
            rows) cap=64000000000 vcap=60000000000 ;;
            full) cap=127999999950 vcap=119999999980 ;;
            resume)
                sp=2 cap=127999999900 vcap=119999999960
                if [[ $id == d3 ]]; then first=0 passes=0 last=0 censored=true projected=0 fits=false; fi
                if [[ -n ${BAD_PARENT:-} ]]; then old=wrong; fi ;;
        esac
        race+=',"'"$stage"'":{"attempted":true,"verified":true,"charged_full":false,"work_limit":'$cap',"verify_work_limit":'$vcap',"seconds":300,"elapsed_ns":55,"work":50,"verify_work":20,"certify_work":5,"improvement_work":45,"lower_bound":'$lo',"upper_bound":'$hi',"proof_sha256":"'$prior'","prior_proof_sha256":"'$old'","starter_lower":'$lo',"status":"unchanged","passes":'$passes',"restored":true,"checkpointed":true,"first_round_work":'$first',"first_round_lower":'$last',"second_round_work":0,"second_round_lower":0,"startup_rows":2,"startup_columns":4,"startup_pivots":2,"first_round_pivots":4,"first_attempt_work":20,"interrupted_round":'$censored',"censored":'$censored',"observed_work":25,"forecast_work":'$projected',"forecast_fits":'$fits',"forecast_budget":1000,"startup_work":8,"snapshot_pass":2,"start_pass":'$sp'}'
    done
    race+='},'
    if [[ -n ${BAD_COST:-} ]]; then work=$((work-1)); fi
fi
echo "$core"',"starter_policy":"'$policy'","prior_proof_sha256":"'$prior'","starter_lower":'$lo',"work":'$work',"certify_work":5,"improvement_work":'$((work-5))',"verify_work":'$verify',"peak_bytes":100,'"$race"'"discovery":{'"$root"'"branch_work":10,"branch_pivots":3,"branch_nodes":1,"branch_proved":false,"restore_policy":"'$mode'","pilot_rounds":0,"checkpointed":true,"status":"unchanged","passes":2,"restored":true,"first_round_work":20,"first_round_lower":'$lo',"second_round_work":40,"second_round_lower":'$lo'}}' > run/RESULT.json
/bin/cat run/RESULT.json
exit 3
MOCK
chmod +x "$tmp/mock"
cmd=("$here/benchmark-completion.sh" --binary "$tmp/mock" --r7 "$2" --r10 "$4" --jobs 3)
"${cmd[@]}" --out "$tmp/out"
sha256sum --quiet -c "$tmp/out"/{pins,trials,outputs}.sha256
awk -F '\t' 'NF!=44 || ($2=="keep" && ($19!=50 || $21!=50 || $26!="true")) || ($2=="restart" && $19!=100) {exit 1} END{if(NR!=16)exit 1}' "$tmp/out/results.tsv"
awk -F '\t' 'NF!=38 {exit 1} END{if(NR!=19)exit 1}' "$tmp/out/stages.tsv"
awk -F '\t' 'NF!=13 || ($2=="keep" && $8!="live") || ($2=="restart" && ($1=="d3" ? ($8!="censored" || $11!="-") : ($8!="complete" || $10!=-5))) {exit 1} END{if(NR!=7)exit 1}' "$tmp/out/forecasts.tsv"
awk -F '\t' 'NR>1 && ($14!=300 || $15<1000000000){exit 1} END{if(NR!=4)exit 1}' "$tmp/out/comparison.tsv"
awk -F "\t" 'NR>1 && ($2!="true" || $3!="true" || $4!="true" || $5!="true"){exit 1} END{if(NR!=4)exit 1}' "$tmp/out/prefixes.tsv"
if BAD_COST=1 "${cmd[@]}" --cases d4 --arms restart --out "$tmp/cost" 2>"$tmp/error"; then exit 1; fi
grep -q 'ledger or publication mismatch' "$tmp/error"
if BAD_PARENT=1 "${cmd[@]}" --cases d3 --arms restart --out "$tmp/parent" 2>"$tmp/error"; then exit 1; fi
grep -q 'continuation parent' "$tmp/error"
if "${cmd[@]}" --cases d1 --arms rows --work 800 --out "$tmp/caps" 2>"$tmp/error"; then exit 1; fi
grep -q 'R10 production caps differ' "$tmp/error"
echo 'completion harness tests passed'
