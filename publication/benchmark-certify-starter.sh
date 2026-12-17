#!/usr/bin/env bash
# Read-only breakdown for archived fixed-input runs from either CLI generation.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
[[ $# == 1 && -s $1/stages.tsv && -s $1/comparison.tsv ]] || {
    echo 'Usage: publication/benchmark-certify-starter.sh OUTPUT' >&2
    exit 2
}
root=$(realpath -e -- "$1")
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab case source arm pass starter_lower final_lower discovery_gain starter_work_limit starter_time_ns \
    starter_blocks starter_intrinsic certify_work improvement_work internal_verify_work replay_work directory
while IFS=$'\t' read -r -a r; do
    [[ ${r[0]} != case ]] || continue
    [[ ${#r[@]} == 31 && ${r[30]} =~ ^d([1-9]|10)/(tree|founder)/(candidate|baseline)/pass-[0-9]+$ ]]
    dir=$root/${r[30]}
    cmp -- "$dir/certify.json" "$dir/run/RESULT.json"
    shared='verified lower_bound upper_bound source_sha256 proof_sha256'
    expected=$(tab true "${r[4]}" "${r[5]}" "${r[25]}" "${r[26]}")
    for path in "$dir/certify.json" "$dir/verify.json"; do
        [[ $(fields "$path" "$shared") == "$expected" ]]
    done
    work=$(fields "$dir/certify.json" 'certify_work improvement_work verify_work')
    [[ $work == "$(tab "${r[14]}" "${r[15]}" "${r[16]}")" && $(fields "$dir/verify.json" verify_work) == "${r[17]}" ]]
    initial=- gain=- cap=- ns=- blocks=- intrinsic=-
    if grep -q '"starter_lower":' "$dir/certify.json"; then
        data=$(fields "$dir/certify.json" 'starter_lower starter_work_limit starter_time_ns starter_blocks starter_intrinsic')
        read -r initial cap ns blocks intrinsic <<< "$data"
        [[ $initial =~ ^[0-9]+$ && $initial -le ${r[4]} ]]
        gain=$((r[4]-initial))
    fi
    tab "${r[@]:0:4}" "$initial" "${r[4]}" "$gain" "$cap" "$ns" "$blocks" "$intrinsic" "$work" "${r[17]}" "${r[30]}"
done < "$root/stages.tsv"
