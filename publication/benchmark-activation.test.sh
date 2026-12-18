#!/usr/bin/env bash
# Synthetic reports exercise the command contract, identity checks and fold arithmetic.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tmp=$(mktemp -d)
cleanup() {
    find "$tmp" -type f -exec unlink -- '{}' ';'
    find "$tmp" -depth -type d -empty -exec rmdir -- '{}' ';'
}
trap cleanup EXIT
export targets="$here/../docs/atg/horizons_intervals.tsv"
cat > "$tmp/fixture" <<'MOCK'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
export PATH=/bin:/usr/bin
hash() { sha256sum < "$1" | cut -d' ' -f1; }
arm=${PWD##*/}; name=$(basename "$(dirname "$PWD")")
id=d7
case "$name" in check3) id=d3;; bank4) id=d4;; no1) id=d1;; esac
read -r upper obs ref < <(awk -v d="$id" '$1==d{print $3,$7,$8}' "$targets")
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && $3 == "$PWD/replay" && $(ls -A "$3" | wc -l) == 2 ]]
    dir=replay
else
    [[ $1 == certify && $2 == --resume && -s $3/discovery.bin &&
       "$*" == *" --activation $arm --branch-percent 0 "* && "$*" != *" --probe "* && "$*" != *" --guards "* ]]
    dir=run
    mkdir run
    cp "$3/source.pb" run/source.pb
    prior=$(hash "$3/proof.txt")
    echo "$arm" > run/proof.txt
fi
start=$((upper-8))
gain=1 action=$arm
case "$arm" in
    seed) gain=0 ;;
    none) action=guard ;;
    refit) gain=4 ;;
    same) gain=2 ;;
    frozen) gain=3 ;;
    integer) action=probe ;;
esac
if [[ $name == check3 && $arm == same ]]; then gain=5; fi
if [[ $name == no1 ]]; then gain=0; fi
if [[ ${FAULT:-} == replay && $1 == verify && $arm != seed ]]; then gain=0; fi
low=$((start+gain))
common='"verified":true,"lower_available":true,"upper_available":true,"ua_available":true,"globally_optimal":false,"actual_ua":0,"proof_version":5,"verify_work":31'
common+=',"lower_bound":'"$low"',"upper_bound":'"$upper"',"gap":'"$((upper-low))"
common+=',"proof_sha256":"'"$(hash "$dir/proof.txt")"'","source_sha256":"'"$(hash "$dir/source.pb")"'","observations_sha256":"'"$obs"'","reference_sha256":"'"$ref"'"'
if [[ $1 == verify ]]; then printf '{"status":"verified",%s}\n' "$common"; exit; fi
trigger=true eval=true pass=5 t=32 end=45 top=3 paid=4 fp=18446744073709551601
if [[ $arm == integer ]]; then t=33; fi
if [[ $name == no1 ]]; then trigger=false eval=false pass=0 t=0 end=0 top=0 paid=0 action=guard; fi
if [[ $name == b7 && $arm == same ]]; then eval=false; fi
if [[ ${FAULT:-} == mismatch && $arm == same ]]; then fp=18446744073709551602; fi
if [[ ${FAULT:-} == work ]]; then end=1000; fi
frame_t=$t
if [[ $frame_t == 0 ]]; then frame_t=32; fi
complete=$trigger
if [[ $arm == none ]]; then complete=false; fi
frame='{"pass":5,"work":'"$frame_t"',"lower":'"$start"',"bonus":0,"stale":0,"full":false,"near":'"$trigger"',"restored":true,"paid":2,"prior_paid":1,"paid_added":1,"paid_removed":0,"binding":12,"prior_binding":12,"binding_added":1,"binding_removed":1,"columns":30,"charge_n":'"$start"',"charge_d":1,"prior_charge_n":'"$((start-1))"',"prior_charge_d":1,"prior_repair_work":12,"prior_repairs":1,"point_age":0,"prior_point_age":0,"point_live":0,"action":"'"$action"'"}'
activation='{"mode":"'"$arm"'","triggered":'"$trigger"',"trigger_pass":'"$pass"',"trigger_work":'"$t"',"trigger_lower":'"$start"',"trigger_rows":24,"trigger_columns":30,"intervention_work":'"$end"',"intervention_lower":'"$low"',"intervention_complete":'"$complete"',"frozen":'"$trigger"',"observed":1,"fingerprint":'"$fp"',"dormant":22,"checked":0,"rounded":4,"violated":2,"checked_violated":0,"rounded_violated":2,"top_k":'"$top"',"overlap":1,"direct_mean":22,"residual_mean":20,"spectral_share":800000,"evaluated":'"$eval"',"limited":false,"work":4,"activated":'"$paid"',"activated_mass":500000,"direct_hits":2,"direct_mass":250000,"residual_hits":1,"residual_mass":125000}'
# Only the residual predictors distinguish d7 from d3 and d4.
if [[ $id == d7 ]]; then
    activation=$(sed -e 's/"overlap":1/"overlap":2/' -e 's/"spectral_share":800000/"spectral_share":0/' \
        -e 's/"residual_mean":20/"residual_mean":0/' <<< "$activation")
elif [[ $id == d3 || $id == d4 ]]; then
    activation=$(sed -e 's/"overlap":1/"overlap":0/' -e 's/"spectral_share":800000/"spectral_share":1000000/' \
        -e 's/"residual_mean":20/"residual_mean":1000000/' <<< "$activation")
fi
cat <<EOF | tee run/RESULT.json
{"status":"bounded",$common,"prior_proof_sha256":"$prior","work":80,"certify_work":20,"improvement_work":60,"peak_bytes":11,"elapsed_ns":400,"starter_lower":$start,"starter_work_limit":0,"starter_blocks":0,"starter_intrinsic":0,"discovery":{"status":"verified","restored":true,"start_pass":5,"passes":2,"branch_percent":0,"branch_work":0,"early_attempted":false,"early_point_work":0,"early_gain_work":0,"early_gain_lower":0,"guard_work":0,"guard_added":0,"temporal":{"policy":"observe","count":1,"dropped":0,"feature_work":1,"refit_work":1,"action_work":10,"action_lower":$low,"frames":[$frame]},"activation":$activation}}
EOF
exit 3
MOCK
chmod +x "$tmp/fixture"
for n in a7 b7 check3 no1 bank4; do
    mkdir "$tmp/$n"
    echo source > "$tmp/$n/source.pb"
    echo receipt > "$tmp/$n/proof.txt"
    echo "$n" > "$tmp/$n/discovery.bin"
    printf '%s\td%s\t%s\n' "$n" "${n: -1}" "$tmp/$n" >> "$tmp/parents"
done
cli="$here/benchmark-activation.sh"
cmd=("$cli" --binary "$tmp/fixture" --parents "$tmp/parents" --late-work 150)
"${cmd[@]}" --inputs a7,b7,check3,no1 --out "$tmp/main" >"$tmp/stdout"
if FAULT=replay "${cmd[@]}" --inputs a7 --out "$tmp/bad" --arms same 2>"$tmp/error"; then exit 1; fi
grep -q 'replay mismatch' "$tmp/error"
"$cli" --score "$tmp/score" "$tmp/main"
awk -F '\t' '$1=="b7" && $3=="matched" && $6==4 {ok=1} $1=="no1" && $3=="no-trigger" {missing=1}
    END {if(!ok || !missing || NR!=5)exit 1}' "$tmp/score/coverage.tsv"
awk -F '\t' '$1=="train_best" && $2==3 && $3==2 {ok=1} END{if(!ok || NR!=11) exit 1}' "$tmp/score/summary.tsv"
awk -F '\t' '$3=="train_best" {
    if (($2=="d7" && $4!="same") || ($2=="d3" && $4!="refit")) exit 1
    valid++
} END {if(valid!=3) exit 1}' "$tmp/score/decisions.tsv"
awk -F '\t' '$1=="residual" && $2=="mass" && $3==14 && $4==2 && $5<0.000001 {ok=1}
    END {if(!ok) exit 1}' "$tmp/score/accuracy.tsv"
awk -F '\t' '$1=="same" && $2==2 && $3==2 && $4==-1 && $5==-.125 {ok=1}
    END {if(!ok) exit 1}' "$tmp/score/paired.tsv"
"${cmd[@]}" --inputs bank4 --out "$tmp/panel" >"$tmp/log"
"$cli" --score "$tmp/pooled" "$tmp/main" "$tmp/panel" >"$tmp/log"
awk -F '\t' '$1=="bank4" && $3=="direct" && $4=="refit" {direct=1}
    $1=="bank4" && $3=="residual" && $4=="same" {residual=1}
    END {if(!direct || !residual) exit 1}' "$tmp/pooled/decisions.tsv"
# A one-bit change in a fingerprint above 2^53 must survive text handling.
FAULT=mismatch "${cmd[@]}" --inputs a7 --out "$tmp/mismatch" > "$tmp/log"
"$cli" --score "$tmp/drift" "$tmp/mismatch" >"$tmp/log"
grep -q 'different-prefix' "$tmp/drift/coverage.tsv"
FAULT=work "${cmd[@]}" --inputs a7 --out "$tmp/work" > "$tmp/log"
if "$cli" --score "$tmp/budget" "$tmp/work" 2>"$tmp/error"; then exit 1; fi
grep -q 'inconsistent charges' "$tmp/error"
echo altered >> "$tmp/main/b7/refit/temporal.json"
if "$cli" --score "$tmp/altered" "$tmp/main" >"$tmp/log" 2>"$tmp/error"; then exit 1; fi
echo 'activation harness fixture passed'
