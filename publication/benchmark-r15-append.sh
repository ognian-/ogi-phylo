#!/usr/bin/env bash
# Compare full reconstruction with construction of only the new rows.
# The same canonical catalog is checked byte for byte in both treatments.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 4 || $# == 5 )) || die 'usage: benchmark-r15-append.sh R14_ARCHIVE R15_ARCHIVE BINARY NEW_OUTPUT [audit]'
old=$(realpath -e -- "$1")
runs=$(realpath -e -- "$2")
bin=$(realpath -e -- "$3")
verify=$old/final/install/bin/larch3
stage=$runs/prices/parent/run
file=$runs/prices/pair/expanded.bank
[[ $(digest "$runs/append/larch3") == e530e5cc4c5171ca792a067f71566b9fa2b28290d69bbb807ddfbf74c5581d6a ]] || die 'missing full-rebuild pilot'
mkdir -- "$4"
out=$(realpath -e -- "$4")
sha256sum -- "$runs/append/larch3" "$verify" "$bin" "$file" "$stage"/{source.pb,proof.txt,discovery.bin} > "$out/inputs.sha256"
keys='lower_bound upper_bound target_rows final_rows appended appended_cuts basis basis_used shifted_keys pivots append_work pricing_work work verify_work peak_bytes numerator denominator'
header="arm $keys proof_sha256"
echo "${header// /$'\t'}" > "$out/results.tsv"
for arm in rebuild extend; do
    dest=$out/$arm
    mkdir "$dest"
    if (( $# == 5 )); then
        [[ $5 == audit ]] || die 'expected audit'
        if [[ $arm == rebuild ]]; then run=$runs/prices/pair/run; else run=$runs/growth/pair-fast; fi
    else
        producer=$bin
        if [[ $arm == rebuild ]]; then producer=$runs/append/larch3; fi
        run=$out/$arm-run
        PATH=/nonexistent "$producer" refit --fast --history --resume "$stage" --append "$file" \
            --work 400000000000 --verify-work 100000000000 --seconds 3600 --memory-mib 4096 \
            --out "$run" > "$out/$arm.json"
        cmp "$out/$arm.json" "$run/RESULT.json"
    fi
    report=$run/RESULT.json
    hist=$run/HISTORY.tsv
    sha256sum -- "$report" "$hist" "$run"/{discovery.bin,source.pb,proof.txt} >> "$out/inputs.sha256"
    [[ $(fields "$report" 'verified converged basis_used appended history_sha256') == "$(tab true true true 2 "$(digest "$hist")")" &&
        $(awk '$1=="P" {print $3}' "$hist") == "$(digest "$stage/proof.txt")" ]] || die "wrong extension $arm"
    cp -- "$run"/{source.pb,proof.txt} "$dest/"
    PATH=/nonexistent "$verify" verify --certificate "$dest" --verify-work 100000000000 --seconds 1200 \
        --memory-mib 4096 > "$dest/checked.json"
    sha=$(digest "$dest/proof.txt")
    identity=$(row "$here/../docs/atg/horizons_intervals.tsv" d4 | cut -f7,8)
    [[ $(fields "$dest/checked.json" 'verified lower_bound upper_bound observations_sha256 reference_sha256 proof_sha256') == \
       "$(tab true 11047 14227 "$identity" "$sha")" ]] || die "$arm wrong endpoint"
    # Check every payment and every floating price bit in the result.
    awk -F '\t' 'BEGIN{OFS=FS} $1=="F"{$3=0} {print}' "$hist" | sha256sum > "$dest/trajectory"
    if [[ $arm == rebuild ]]; then
        control=$run
    else
        cmp "$control/proof.txt" "$run/proof.txt"
        cmp "$control/discovery.bin" "$run/discovery.bin"
        cmp "$out/rebuild/trajectory" "$dest/trajectory"
    fi
    tab "$arm" "$(fields "$report" "$keys")" "$sha" | tee -a "$out/results.tsv"
done
sha256sum --quiet -c "$out/inputs.sha256"
