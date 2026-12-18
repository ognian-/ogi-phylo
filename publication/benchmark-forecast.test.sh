#!/usr/bin/env bash
# Four synthetic parents. Two share a dataset and a proof. Holding out
# either alone would give the wrong recommendation for that dataset.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
mkdir data
tab() { local IFS=$'\t'; echo "$*"; }
tab name case mode arm cpu work_cap lower upper gap historical_lower source_sha256 parent_proof parent_state parent_lower proof_sha256 \
    work certify_work improvement_work starter_lower restored count dropped >data/results.tsv
frame() {
    printf '{"pass":5,"work":%d,"lower":%d,"bonus":0,"stale":0,"full":false,"near":true,"restored":true,"paid":4,"prior_paid":4,"paid_added":1,"paid_removed":1,"binding":4,"prior_binding":4,"binding_added":1,"binding_removed":1,"columns":8,"charge_n":100,"charge_d":1,"prior_charge_n":99,"prior_charge_d":1,"prior_repair_work":0,"prior_repairs":0,"point_age":0,"prior_point_age":0,"point_live":0,"action":"ordinary"}' "$1" "$2"
}
for n in a b c d; do
    case $n in a|b) id=d1;; c) id=d7;; d) id=d10;; esac
    for a in plain guards early refit deferred temporal; do
        dir=data/$n/$a
        mkdir -p "$dir"
        lb=100
        if [[ $id == d1 && $a == guards ]]; then lb=103; fi
        if [[ $id != d1 && $a == early ]]; then lb=102; fi
        tab "$n" "$id" late "$a" 0 100 "$lb" 150 "$((150-lb))" 105 s "$id" "$n" 99 h 80 10 70 99 true 2 0 >"$dir/result.tsv"
        cat "$dir/result.tsv" >>data/results.tsv
        echo "{\"verified\":true,\"lower_bound\":$lb,\"upper_bound\":150,\"source_sha256\":\"s\",\"proof_sha256\":\"h\"}" >"$dir/checked.json"
        # Q1 has only the starter. Q2 sees the first fit. Q3 must clamp
        # the later, overoptimistic candidate at its checked final value.
        initial=20
        [[ $a != guards ]] || initial=21
        echo "{\"frames\":[$(frame "$initial" 100),$(frame 60 120)]}" >"$dir/temporal.json"
        sha256sum "$tmp/$dir"/*.{json,tsv} >"$dir/trial.sha256"
    done
done
sha256sum "$tmp/data/results.tsv" >data/pins.sha256
"$here/benchmark-forecast.sh" scored data >/dev/null
awk '$3==1 && !$5 && $6=="before-fit" && $7==30 && $8==31 {seen++}
    END{exit seen!=4}' scored/coverage.tsv
if grep -q $'^a\td1\t1\t' scored/predictions.tsv; then exit 1; fi
awk '$3=="guards" && $1=="a" && $7==99 && $8==100 && $9==103 && $10==103 {seen++}
    END{exit seen!=1}' scored/horizons.tsv
awk '$3==4 && $4~/^(train_best|static|history)$/ {
        if ($5!=($2=="d1" ? "early" : "guards")) exit 1
        seen++
    } END{if (seen!=12) exit 1}' scored/predictions.tsv
awk '$1==4 && $2=="history" && $3==4 && $4==3 && $5==4 && $8>2.33 && $8<2.34 && $9==0 {seen++}
    $1==4 && $2=="hindsight" && $12==4 {uniform++}
    END{exit seen!=1 || uniform!=1}' scored/summary.tsv
reject() {
    if "$here/benchmark-forecast.sh" "$1" data >/dev/null 2>&1; then echo "accepted $1" >&2; exit 1; fi
}
sed -i 's/"charge_n":100/"charge_n":101/' data/a/early/temporal.json
reject corrupt
sha256sum "$tmp/data/a/early"/*.{json,tsv} >data/a/early/trial.sha256
reject unmatched
echo "forecast holdout, cap alignment and validation checks passed"
