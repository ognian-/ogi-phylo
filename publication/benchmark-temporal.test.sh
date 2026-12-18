#!/usr/bin/env bash
# The fixture is a stand-in for the CLI and never solves a phylogeny.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
[[ $# == 0 || ( $# == 4 && $1 == --r5 && $3 == --r7 ) ]] || { echo "usage: $0 [--r5 DIR --r7 DIR]" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
read -r fixture_obs fixture_ref < <(awk '$1=="d7" {print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")
export fixture_obs fixture_ref
cat > "$tmp/test-native" <<'MOCK'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent ]]
export PATH=/bin:/usr/bin
hash() { sha256sum < "$1" | cut -d' ' -f1; }
arm=${PWD##*/}
if [[ $1 == verify ]]; then
    [[ $2 == --certificate && $3 == "$PWD/replay" && $(ls -A "$3" | wc -l) == 2 ]]
    dir=replay
else
    [[ $1 == certify && "$*" == *" --branch-percent 0 "* ]]
    dir=run
    mkdir run
    prior= restored=false
    if [[ $2 == --resume ]]; then
        [[ -s $3/discovery.bin ]]
        cp "$3/source.pb" run/source.pb
        prior='"prior_proof_sha256":"'"$(hash "$3/proof.txt")"'",'
        restored=true
    else
        [[ $2 == --source && $4 == --starter-work && $5 == 2400000000 ]]
        cp "$3" run/source.pb
    fi
    echo "$arm" > run/proof.txt
    policy=observe
    case "$arm" in
        guards) [[ "$*" == *" --guards "* ]] ;;
        early) [[ "$*" == *" --early-challenger "* ]] ;;
        plain) [[ "$*" != *" --guards "* && "$*" != *" --early-challenger "* ]] ;;
        *) policy=$arm ;;
    esac
    [[ "$*" == *" --probe $policy "* ]]
fi
low=4245
if [[ $arm != seed ]]; then low=4246; fi
if [[ ${FAULT:-} == replay && $1 == verify && $arm != seed ]]; then low=4245; fi
common='"verified":true,"lower_available":true,"upper_available":true,"ua_available":true,"globally_optimal":false,"actual_ua":0,"proof_version":5,"verify_work":31'
common+=',"lower_bound":'"$low"',"upper_bound":4247,"gap":'"$((4247-low))"
common+=',"proof_sha256":"'"$(hash "$dir/proof.txt")"'","source_sha256":"'"$(hash "$dir/source.pb")"'","observations_sha256":"'"$fixture_obs"'","reference_sha256":"'"$fixture_ref"'"'
if [[ $1 == verify ]]; then printf '{"status":"verified",%s}\n' "$common"; exit; fi
cat <<EOF | tee run/RESULT.json
{"status":"bounded",$common,$prior"work":80,"certify_work":20,"improvement_work":60,"peak_bytes":11,"elapsed_ns":400,"starter_lower":4245,"starter_work_limit":20,"starter_blocks":1,"starter_intrinsic":42,"discovery":{"status":"verified","restored":$restored,"start_pass":5,"passes":2,"branch_percent":0,"branch_work":0,"early_attempted":false,"early_point_work":0,"early_gain_work":0,"early_gain_lower":0,"guard_work":0,"guard_added":0,"temporal":{"policy":"$policy","count":1,"dropped":0,"feature_work":1,"refit_work":1,"action_work":10,"action_lower":4246,"frames":[{"lower":4245,"work":42}]}}}
EOF
exit 3
MOCK
chmod +x "$tmp/test-native"
driver=("$here/benchmark-temporal.sh" --binary "$tmp/test-native")
for parent in bank1 bank2; do
    mkdir "$tmp/$parent"
    echo source > "$tmp/$parent/source.pb"
    echo receipt > "$tmp/$parent/proof.txt"
    echo "$parent" > "$tmp/$parent/discovery.bin"
    printf '%s\td7\t%s\n' "$parent" "$tmp/$parent" >> "$tmp/parents"
done
test_driver=("${driver[@]}" --parents "$tmp/parents" --inputs bank1,bank2 --late-work 150)
"${test_driver[@]}" --out "$tmp/ok"
awk -F '\t' 'NR==2 {proof=$5; bank=$6} NR==3 {if ($5!=proof || $6==bank)exit 1}' "$tmp/ok/roster.tsv"
awk -F '\t' 'NR>1 && ($6!=150 || $7!=4246 || NF!=45) {exit 1} END{if(NR!=13)exit 1}' "$tmp/ok/results.tsv"
grep -Fq '"frames":[{"lower":4245,"work":42}]' "$tmp/ok/bank2/temporal/temporal.json"
if FAULT=replay "${test_driver[@]}" --out "$tmp/bad" --arms plain 2>"$tmp/error"; then exit 1; fi
grep -q 'replay mismatch' "$tmp/error"
sed 's/d7/d3/' "$tmp/parents" > "$tmp/wrong"
if "${driver[@]}" --parents "$tmp/wrong" --inputs bank1 --out "$tmp/case" 2>"$tmp/error"; then exit 1; fi
grep -q 'identity mismatch' "$tmp/error"
if (($#)); then
    "${driver[@]}" "$@" --inputs cold7,control7 --arms deferred --out "$tmp/archives"
fi
echo "temporal driver fixture passed"
