#!/usr/bin/env bash
# The same saved basis and generation budget in both interventions.
set -euo pipefail
export LC_ALL=C
(( $# == 5 )) || { echo 'usage: refit R15 CASEDIR SCORE CPU NEW_DIR' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
e=$(realpath -e -- "$1")
t=$(realpath -e -- "$2")
bin=$(realpath -e -- "$3")
taskset -cp "$4" $$ >/dev/null
mkdir -- "$5"
o=$(realpath -e -- "$5")
app=$e/final/install/bin/larch3
(cd "$t"; sha256sum --quiet -c PLAN.sha256 decision.sha256 inputs.sha256)
IFS=$'\t' read -r r f < "$t/source.tsv"
[[ $f == 1 && $(basename -- "$t") == r16-d4-4-1 ]]
fields(){ awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
sha256sum -- "$bin" "$app" "$t/PLAN.sha256" "$here/benchmark-r16-forecast-refit.sh" >"$o/inputs.sha256"
printf 'case\tarm\tpaid\told_n\told_d\told_cap_ticks\tfit_n\tfit_d\tfit_cap_ticks\tgain_low\tgain_high\tlower\twork\tverify_work\telapsed_ns\tproof\n' >"$o/paired.tsv"
for arm in direct attack-near;do
    fit=$o/$arm
    "$here/benchmark-r15-prices-fit.sh" "$app" "$e/growth/d4-tail" "$r/HISTORY.tsv" \
      "$f" "$t/$arm.txt" "$fit" "$4" >"$fit.log"
    (cd -- "$fit";sha256sum --quiet -c SHA256SUMS)
    mkdir -- "$fit-proof"
    cp "$fit/run"/{proof.txt,source.pb} "$fit-proof/"
    env PATH=/nonexistent "$app" verify --certificate "$fit-proof" --seconds 1200 \
      --verify-work 100000000000 --memory-mib 4096 >"$fit-replay.json"
    [[ $(fields "$fit-replay.json" 'verified lower_bound upper_bound') == \
       "$(fields "$fit/log.json" 'verified lower_bound upper_bound')" ]]
    line=$(cd "$t"; "$bin" fit "$(basename -- "$t")" "$arm" "$fit")
    printf '%s\t%s\t%s\n' "$line" "$(fields "$fit/log.json" 'work verify_work elapsed_ns')" \
      "$(sha256sum <"$fit-proof/proof.txt"|cut -d' ' -f1)" >>"$o/paired.tsv"
done
sha256sum --quiet -c "$o/inputs.sha256"
(cd -- "$o"; sha256sum -- inputs.sha256 *.tsv *-replay.json */SHA256SUMS >SHA256SUMS)
