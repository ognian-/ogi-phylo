#!/usr/bin/env bash
# Audit every reported boundary in a fresh directory using the old verifier.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 4 || $# == 5 )) || die 'usage: benchmark-r16-depth-collect.sh BIN R15_ARCHIVE TRIAL_ROOT NEW_REPORT [live]'
[[ ${5:-live} == live ]] || die 'unknown mode'
bin=$(realpath -e -- "$1")
prior=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
mkdir -- "$4"
out=$(realpath -e -- "$4")
verify=$prior/final/install/bin/larch3
[[ $(digest "$verify") == 14a4e98171742637db43e7c7d7cef3e0243767f513e2c93cc8a85779a2b5676e ]] || die 'verifier mismatch'
src=$here/benchmark-r16-depth-check.cpp
g++ -std=c++20 -O1 "$src" -o "$out/check"
sha256sum -- "$bin" "$verify" "$src" "$here"/benchmark-r1{5-forecast-cover,4-forecast-reader,3-forecast-data}.hpp \
    "$here"/benchmark-r16-depth{.sh,-collect.sh,-plan.md} > "$out/inputs.sha256"
keys='prior lower_bound upper_bound rounds numerator denominator target_rows depth_calls depth_batches depth_empty depth_limited depth_parents depth_groups depth_offered depth_pool added new_paid depth_work depth_nomination_work generation_work pricing_work round_pricing_work pivots round_pivots reused work verify_work peak_bytes'
header="case arm status $keys replay_work proof_sha256"
echo "${header// /$'\t'}" > "$out/results.tsv"
tab case arm frame work pivots numerator denominator floor cover_ticks scale added paid new_paid earlier_reactivated > "$out/frames.tsv"
tab case arm first_packing_crossing crossing_work old_cover new_cover scale added paid shared_menu recovered_full_paid paid_in_both > "$out/overlap.tsv"
for arm in 4-all 4-direct 4-first 2-all 1-all; do
  for id in d3 d4; do
    base=$prior/growth/$id-tail
    pin=$(digest "$base/proof.txt")
    old=$(row "$here/R15.tsv" "$id" | cut -f5)
    cap=180000000000
    if [[ $id == d4 ]]; then cap=90000000000; fi
    [[ $pin == "$(row "$here/R15-growth.tsv" "$id" tail | cut -f54)" ]] || die 'wrong parent'
        sweeps=${arm%-*}
        policy=${arm#*-}
        d=$root/$id/$arm
        run=$d/run
        if [[ ${5:-} == live ]]; then
            until [[ -s $d/code ]]; do sleep 8; done
        fi
        full=$root/$id/4-all/run/HISTORY.tsv
        if [[ ! -s $full ]]; then full=-; fi
        printf '%q ' PATH=/nonexistent "$bin" refit --fast --history --resume "$base" --out "$run" \
            --rounds "$((4/sweeps))" --sweeps "$sweeps" --nominate "$policy" \
            --work "$cap" --verify-work 120000000000 --seconds 1800 --memory-mib 4096 |
            { cat; echo; } | cmp - "$d/cmd.sh"
        sha256sum --quiet -c "$d/inputs.sha256"
        sha256sum -- "$d"/{cmd.sh,inputs.sha256,stdout.json,stderr,code} >> "$out/inputs.sha256"
        if [[ $(cat "$d/code") == 2 ]]; then
            [[ ! -e $run && ! -s $d/stdout.json ]] && grep -Eq 'limit reached|deadline reached' "$d/stderr" || die 'unexpected censoring'
            missing=()
            for field in $keys replay proof; do missing+=(-); done
            tab "$id" "$arm" capped "${missing[@]}" >> "$out/results.tsv"
            continue
        fi
        [[ $(cat "$d/code") == 0 ]] || die 'unexpected exit status'
        report=$run/RESULT.json
        hist=$run/HISTORY.tsv
        cmp "$d/stdout.json" "$report"
        sha256sum -- "$report" "$hist" "$run"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
        meta='verified mode fast incremental history_sha256 prior sweeps nominate depth_calls depth_batches'
        [[ $(fields "$report" "$meta") == "$(tab true full true true "$(digest "$hist")" "$old" "$sweeps" "$policy" 4 "$((4/sweeps))")" ]] || die "trial mismatch $id $arm"
        read -r spent replay added keep rounds empty count peak < <(fields "$report" 'work verify_work added depth_selected rounds depth_empty history_frames peak_bytes')
        (( spent <= cap && replay <= 120000000000 && added == keep && rounds + empty == 4/sweeps &&
            count == rounds + 1 && peak <= 4294967296 )) || die "accounting mismatch $id $arm"
        [[ $(awk '$1=="P" {print $3}' "$hist") == "$pin" ]] || die "opening mismatch $id $arm"
        receipt=$out/$id-$arm
        mkdir "$receipt"
        cp -- "$run"/{source.pb,proof.txt} "$receipt/"
        PATH=/nonexistent "$verify" verify --certificate "$receipt" --verify-work 120000000000 \
            --seconds 1800 --memory-mib 4096 > "$receipt/checked.json"
        sha=$(digest "$receipt/proof.txt")
        identity=$(row "$here/../docs/atg/horizons_intervals.tsv" "$id" | cut -f7,8)
        pair='verified lower_bound upper_bound'
        [[ $(fields "$receipt/checked.json" "$pair observations_sha256 reference_sha256 proof_sha256") == \
           "$(tab "$(fields "$report" "$pair")" "$identity" "$sha")" ]] || die "receipt mismatch $id $arm"
        "$out/check" "$id" "$arm" "$hist" "$full" "$old" > "$receipt/frames.tsv" 2> "$receipt/overlap.tsv" ||
            { cat "$receipt/overlap.tsv" >&2; die "history mismatch $id $arm"; }
        [[ $(wc -l < "$receipt/frames.tsv") == "$count" &&
           $(tail -1 "$receipt/frames.tsv" | cut -f6-8,11-12) == "$(fields "$report" 'numerator denominator packing_lower added new_paid')" ]] || die 'final frame mismatch'
        cat "$receipt/frames.tsv" >> "$out/frames.tsv"
        cat "$receipt/overlap.tsv" >> "$out/overlap.tsv"
        tab "$id" "$arm" verified "$(fields "$report" "$keys")" "$(fields "$receipt/checked.json" verify_work)" "$sha" |
            tee -a "$out/results.tsv"
  done
done
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && checksums > SHA256SUMS)
