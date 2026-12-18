#!/usr/bin/env bash
# Run whole, frozen and restricted opening comparisons or audit saved fits.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 6 || $# == 7 )) || die 'usage: benchmark-r15-carry-fit.sh BIN PARENT FROZEN EXPANDED NOMINATIONS NEW_DIR [R15_ARCHIVE]'
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
frozen=$(realpath -e -- "$3")
expanded=$(realpath -e -- "$4")
lists=$(realpath -e -- "$5")
mkdir -- "$6"
out=$(realpath -e -- "$6")
runs=$out
if (( $# == 7 )); then runs=$(realpath -e -- "$7/growth"); fi
(cd "$lists" && sha256sum --quiet -c SHA256SUMS)
pin=$(digest "$base/proof.txt")
[[ $pin == "$(row "$here/R15-growth.tsv" d4 base | cut -f54)" ]] || die 'wrong parent'
sha256sum -- "$bin" "$base"/{proof.txt,source.pb,discovery.bin} "$expanded" "$lists"/{SHA256SUMS,*.bank} > "$out/inputs.sha256"
keys='lower_bound upper_bound target_rows final_rows numerator denominator work verify_work peak_bytes'
header="arm $keys pricing_work pivots paid_new paid_total proof_sha256"
echo "${header// /$'\t'}" > "$out/results.tsv"
for arm in frozen fast4 carry carry-{first,direct,displaced,joint,spectral}; do
    run=$runs/d4-$arm
    cap=200000000000
    options=()
    case $arm in
        frozen) run=$frozen;;
        fast4) cap=500000000000; options=(--incremental --rounds 4);;
        carry) options=(--append "$expanded");;
        *) options=(--append "$lists/${arm#carry-}.bank");;
    esac
    if [[ $arm != frozen && $# == 6 ]]; then
        PATH=/nonexistent "$bin" refit --fast --history --resume "$base" "${options[@]}" \
            --work "$cap" --verify-work 100000000000 --seconds 3600 --memory-mib 4096 --out "$run" > "$out/$arm.json"
        cmp "$out/$arm.json" "$run/RESULT.json"
    fi
    report=$run/RESULT.json
    hist=$run/HISTORY.tsv
    sha256sum -- "$report" "$hist" "$run"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
    [[ $(fields "$report" 'verified converged history_sha256 prior fast target_rows') == "$(tab true true "$(digest "$hist")" 11047 true 52581)" &&
       $(awk '$1=="P" {print $3}' "$hist") == "$pin" ]] || die "wrong fit $arm"
    if [[ $arm == carry* ]]; then
        n=64
        if [[ $arm == carry ]]; then n=296; fi
        [[ $(fields "$report" 'appended appended_cuts basis_used') == "$(tab "$n" 0 true)" ]] || die "$arm append"
    fi
    fit=$(fields "$report" pricing_work)
    pivots=$(fields "$report" pivots)
    paid=$(awk '$1=="M"&&$4~/^p/&&substr($4,2)+0>=48722&&$5>0 {n++} END {print n+0}' "$hist")
    if [[ $arm == fast4 ]]; then
        fit=$((fit+$(fields "$report" round_pricing_work)))
        pivots=$((pivots+$(fields "$report" round_pivots)))
        paid=$(fields "$report" new_paid)
        [[ $(fields "$report" 'rounds reused') == "$(tab 4 4)" &&
           $(digest "$run/proof.txt") == "$(row "$here/R15-growth.tsv" d4 more | cut -f54)" ]] || die "fast4 mismatch"
    fi
    tab "$arm" "$(fields "$report" "$keys")" "$fit" "$pivots" "$paid" "$(fields "$report" paid)" "$(digest "$run/proof.txt")" | tee -a "$out/results.tsv"
done
sha256sum --quiet -c "$out/inputs.sha256"
