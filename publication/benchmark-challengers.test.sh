#!/usr/bin/env bash
# Shell fixtures test the driver only. They never invoke a solver.
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
[[ $# == 2 && $1 == --r5 ]] || { echo "usage: $0 --r5 DIR" >&2; exit 2; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
read -r obs ref < <(awk '$1=="d7" {print $7,$8}' "$here/../docs/atg/horizons_intervals.tsv")
export obs ref
cat > "$tmp/test-native" <<'FIXTURE'
#!/bin/bash
set -euo pipefail
[[ $PATH == /nonexistent && "$*" == *" --verify-work 1000 "* ]]
export PATH=/bin:/usr/bin
arm=${PWD##*/}
guards=0 attempted=false point=0 lower=4200
case "$arm" in
    fractional) guards=10 lower=4201 ;;
    early) guards=11 attempted=true point=17 lower=4203 ;;
esac
if [[ $1 == certify ]]; then
    [[ "$*" == *" --branch-percent 0 "* && "$*" == *" --starter-work 20 "* ]]
    case "$arm" in
        plain) [[ "$*" != *--guards* && "$*" != *--early-challenger* ]] ;;
        fractional) [[ "$*" == *--guards* && "$*" != *--early-challenger* ]] ;;
        early) [[ "$*" == *--early-challenger* ]] ;;
    esac
    mkdir run
    cp input.pb run/source.pb
    premise=A
    if [[ ${FAULT:-} == start && $arm == early ]]; then premise=B; fi
    printf 'premise %s\ntopology_certify_stage S elapsed_ns=%s\ntopology_certify_hybrid S %s\n' \
        "$premise" "$guards" "$lower" > run/proof.txt
    touch run/discovery.bin
    dir=run
else
    [[ $1 == verify && $2 == --certificate && $3 == "$PWD/replay" && $(ls -A "$3" | wc -l) == 2 ]]
    dir=replay
    if [[ ${FAULT:-} == replay ]]; then ((++lower)); fi
fi
proof=$(sha256sum < "$dir/proof.txt" | cut -d' ' -f1)
tree=$(sha256sum < "$dir/source.pb" | cut -d' ' -f1)
common='"verified":true,"lower_available":true,"upper_available":true,"globally_optimal":false,"actual_ua":0,"proof_version":5,"verify_work":31,"peak_bytes":11'
common+=',"lower_bound":'"$lower"',"upper_bound":4247,"gap":'"$((4247-lower))"
common+=',"proof_sha256":"'"$proof"'","source_sha256":"'"$tree"'","observations_sha256":"'"$obs"'","reference_sha256":"'"$ref"'"'
if [[ $1 == verify ]]; then printf '{"status":"verified",%s}\n' "$common"; exit; fi
cat <<EOF | tee run/RESULT.json
{"status":"bounded",$common,"starter_policy":"automatic","starter_work_limit":20,"starter_time_ns":100,"starter_lower":4200,"starter_blocks":1,"starter_intrinsic":42,"work":80,"certify_work":20,"improvement_work":60,"elapsed_ns":400,"discovery":{"status":"verified","restored":false,"branch_percent":0,"branch_work":0,"guard_work":$guards,"early_attempted":$attempted,"passes":2,"first_round_work":2,"first_round_lower":4200,"last_pack_n":1,"last_pack_d":1,"survivors":0,"guard_points":0,"guard_cores":0,"guard_offered":0,"guard_added":0,"guard_truncated":0,"early_limited":false,"early_proved":false,"early_pass":1,"early_target":4200,"early_work":$point,"early_ns":1,"early_nodes":1,"early_rows":1,"early_repairs":0,"early_violations":0,"early_added":0,"early_point_work":$point,"early_point_ns":100,"early_gain_work":40,"early_gain_ns":310,"early_gain_lower":${GAIN:-4202}}}
EOF
exit 3
FIXTURE
chmod +x "$tmp/test-native"
driver=("$here/benchmark-challengers.sh" --binary "$tmp/test-native" --r5 "$2" --cases d7 --work 100 --starter-work 20 --verify-work 1000)
"${driver[@]}" --out "$tmp/ok"
grep -Fxq $'d7\t1\t4200\t4201\t4203\t3\t2\t17\t40' "$tmp/ok/comparison.tsv"
FAULT=start GAIN=4210 "${driver[@]}" --out "$tmp/different"
grep -Fxq $'d7\t0\t4200\t4201\t4203\t-\t-\t17\t-' "$tmp/different/comparison.tsv"
if FAULT=replay "${driver[@]}" --out "$tmp/bad" --arms plain 2>"$tmp/error"; then exit 1; fi
grep -q 'replay mismatch' "$tmp/error"
echo "challenger driver fixture passed"
