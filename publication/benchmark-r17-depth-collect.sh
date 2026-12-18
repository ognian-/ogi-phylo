#!/usr/bin/env bash
# Compare fixed input, exact prices, admissions and independent replay.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 5 )) || die 'usage: collect BIN R15_ARCHIVE R16_ARCHIVE TRIAL_ROOT NEW_REPORT'
bin=$(realpath -e -- "$1")
prior=$(realpath -e -- "$2")
old=$(realpath -e -- "$3")
root=$(realpath -e -- "$4")
mkdir -- "$5"
out=$(realpath -e -- "$5")
verify=$old/final/install/bin/larch3
[[ $(digest "$verify") == fe5319c78e1b13f7ac5f3fedec84ab5b91264ca6c01f11e16f576950e7493e1d ]] || die 'verifier mismatch'
src=$here/benchmark-r17-depth-check.cpp
g++ -std=c++20 -O1 -Wall -Wextra "$src" -o "$out/check"
sha256sum -- "$bin" "$verify" "$src" "$here"/benchmark-r1{5-forecast-cover,4-forecast-reader,3-forecast-data}.hpp \
    "$here"/benchmark-r17-depth{.sh,-collect.sh,-plan.md} "$here"/R16-depth{,-supplement}.tsv > "$out/inputs.sha256"
keys='prior lower_bound upper_bound numerator denominator target_rows depth_calls depth_pool added new_paid rescan_rows rescan_added rescan_work rescan_pricing_work rescan_pivots rescan_reused round_pricing_work round_pivots reuse_attempts reused reuse_fallbacks reuse_work work verify_work peak_bytes'
header="case status $keys total replay_work proof_sha256"
echo "${header// /$'\t'}" > "$out/results.tsv"
tab case fresh omitted violations paid direct_paid retained late admitted_full_paid paid_in_both missed_full_paid \
    residual_violations largest_residual direct_cap live_cap full_cap scale small_work final_work \
    final_pivots numerator denominator ceiling > "$out/overlap.tsv"
# Ignore only metering deltas. Compare labels, prices and masses as emitted.
prefix() {
    awk -F'\t' 'BEGIN {OFS="\t"} $1=="E" || ($1=="F" && $2==2) {exit} $1=="F" {$3=0} {print}' "$1"
}
for id in d3 d4; do
    base=$prior/growth/$id-tail
    cap=180000000000
    if [[ $id == d4 ]]; then cap=90000000000; fi
    d=$root/$id
    run=$d/run
    printf '%q ' PATH=/nonexistent "$bin" refit --fast --history --resume "$base" --out "$run" \
        --rounds 1 --sweeps 4 --nominate direct --rescan --work "$cap" --verify-work 120000000000 \
        --seconds 1800 --memory-mib 4096 | { cat; echo; } | cmp - "$d/cmd.sh"
    (cd "$d"; sha256sum --quiet -c inputs.sha256 SHA256SUMS)
    sha256sum -- "$d"/{cmd.sh,inputs.sha256,stdout.json,stderr,code,SHA256SUMS} >> "$out/inputs.sha256"
    if [[ $(cat "$d/code") == 2 ]]; then
        [[ ! -e $run && ! -s $d/stdout.json ]] && grep -Eq 'limit reached|deadline reached' "$d/stderr" || die 'unexpected censoring'
        missing=()
        for field in $keys total replay proof; do missing+=(-); done
        tab "$id" capped "${missing[@]}" >> "$out/results.tsv"
        continue
    fi
    [[ $(cat "$d/code") == 0 ]] || die 'unexpected exit status'
    report=$run/RESULT.json
    hist=$run/HISTORY.tsv
    cmp "$d/stdout.json" "$report"
    sha256sum -- "$report" "$hist" "$run"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
    meta='verified mode fast incremental history_sha256 sweeps nominate depth_calls depth_batches rescan rescan_calls rounds history_frames converged limited violations'
    [[ $(fields "$report" "$meta") == "$(tab true full true true "$(digest "$hist")" 4 direct 4 1 true 1 2 3 true false 0)" ]] ||
        die "trial mismatch $id"
    read -r spent replay added keep pool omitted extra peak < <(fields "$report" 'work verify_work added depth_selected depth_pool rescan_rows rescan_added peak_bytes')
    (( spent <= cap && replay <= 120000000000 && added == keep && added == extra + 64 &&
       pool == omitted + 64 && peak <= 4294967296 )) || die "accounting mismatch $id"
    [[ $(awk '$1=="P" {print $3}' "$hist") == "$(digest "$base/proof.txt")" ]] || die "opening mismatch $id"
    for arm in 4-direct 4-all supplement; do
        if [[ $arm == supplement ]]; then
            [[ $id == d3 ]] || continue
            control=$old/depth/supplement/run
            expected=$(row "$here/R16-depth-supplement.tsv" "$id" | cut -f22)
        else
            control=$old/depth/$id/$arm/run
            expected=$(row "$here/R16-depth.tsv" "$id" "$arm" | cut -f33)
        fi
        [[ $(digest "$control/proof.txt") == "$expected" &&
           $(digest "$control/HISTORY.tsv") == "$(fields "$control/RESULT.json" history_sha256)" ]] ||
            die "changed control $id $arm"
        sha256sum -- "$control"/{RESULT.json,HISTORY.tsv,proof.txt} >> "$out/inputs.sha256"
    done
    cmp <(prefix "$hist") <(prefix "$old/depth/$id/4-direct/run/HISTORY.tsv")
    receipt=$out/$id
    mkdir "$receipt"
    cp -- "$run"/{source.pb,proof.txt} "$receipt/"
    PATH=/nonexistent "$verify" verify --certificate "$receipt" --verify-work 120000000000 \
        --seconds 1800 --memory-mib 4096 > "$receipt/checked.json"
    sha=$(digest "$receipt/proof.txt")
    identity=$(row "$here/../docs/atg/horizons_intervals.tsv" "$id" | cut -f7,8)
    pair='verified lower_bound upper_bound'
    [[ $(fields "$receipt/checked.json" "$pair observations_sha256 reference_sha256 proof_sha256") == \
       "$(tab "$(fields "$report" "$pair")" "$identity" "$sha")" ]] || die "receipt mismatch $id"
    "$out/check" "$id" "$hist" "$old/depth" > "$receipt/overlap.tsv"
    [[ $(cut -f2-4,20-23 "$receipt/overlap.tsv") == \
       "$(fields "$report" 'depth_pool rescan_rows rescan_added rescan_pivots numerator denominator packing_lower')" ]] ||
        die 'final frame mismatch'
    cat "$receipt/overlap.tsv" >> "$out/overlap.tsv"
    tab "$id" verified "$(fields "$report" "$keys")" "$((spent+replay))" "$(fields "$receipt/checked.json" verify_work)" "$sha" |
        tee -a "$out/results.tsv"
done
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && checksums > SHA256SUMS)
