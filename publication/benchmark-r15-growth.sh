#!/usr/bin/env bash
# Reproduce the two growth paths or audit an existing R15 archive in place
# without writing to it. Every recorded endpoint is replayed by R14.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 3 || $# == 4 )) || die 'usage: benchmark-r15-growth.sh R14_ARCHIVE R15_BINARY NEW_OUTPUT [EXISTING_R15_ARCHIVE]'
old=$(realpath -e -- "$1")
bin=$(realpath -e -- "$2")
verify=$old/final/install/bin/larch3
[[ $(digest "$verify") == 83aa6e2b8cc783dae523fa35d310b164c67d4f797a17fd3ff741edda74bfb333 ]] || die 'R14 verifier identity'
mkdir -- "$3"
out=$(realpath -e -- "$3")
runs=$out
collect=false
if (( $# == 4 )); then
    runs=$(realpath -e -- "$4")
    collect=true
else
    mkdir "$runs"/{growth,rotation}
fi
sha256sum -- "$verify" "$bin" "$here"/{benchmark-r15-growth.sh,bench-json.awk} > "$out/inputs.sha256"
keys='lower_bound upper_bound prior target_rows final_rows rounds added new_paid paid numerator denominator work verify_work generation_work pricing_work round_pricing_work round_pivots reuse_attempts reused reuse_fallbacks peak_bytes history_frames history_work converged'
rot='screened scored evaluated rejected_floor rejected_loss lost_n lost_d lost_rows lost_cuts split_ppm left right acquisition_work'
probes='return_rows return_work return_pivots return_hits return_ties return_n return_d return_limited rejected_return rescue_attempts rescue_hits rescue_work rescue_limited'
header="case arm $keys $rot $probes parent_sha256 proof_sha256"
echo "${header// /$'\t'}" > "$out/results.tsv"
tab case arm frame pivots fit_work numerator denominator packing_floor > "$out/frames.tsv"
dashes() { local f a=(); for f in $1; do a+=(-); done; tab "${a[@]}"; }
# Ignore only the cumulative work meter at each frame. In particular
# keep all numerical price bits and coefficients in this comparison.
trajectory() {
    awk -F '\t' 'BEGIN {OFS=FS} $1=="F"{$3=0} {print}' "$1/HISTORY.tsv" | sha256sum | cut -d' ' -f1
}
for id in d3 d4; do
    frozen=$old/growth/$id-tail
    [[ $(digest "$frozen/proof.txt") == "$(row "$here/R14.tsv" "$id" | cut -f11)" ]] ||
        die "parent proof $id"
    sha256sum -- "$frozen"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
    arms=(base fast more tail)
    if [[ $id == d4 ]]; then arms+=(selective directional); fi
    for arm in "${arms[@]}"; do
        name=$id-$arm
        parent=$frozen
        dst=$runs/growth/$name
        producer=$bin
        mode=full
        cap=400000000000
        rounds=2
        options=()
        case $arm in
            base) producer=$verify;;
            more) producer=$verify; parent=$runs/growth/$id-base; rounds=4; cap=500000000000;;
            tail) parent=$runs/growth/$id-more;;
            selective|directional)
                dst=$runs/rotation/$arm
                mode=rotate
                options=(--rotate 1 --selective --deduplicate)
                if [[ $arm == directional ]]; then options+=(--directional); fi;;
        esac
        if ! $collect; then
            cmd=( "$producer" refit --fast --incremental --history --rounds "$rounds"
                  --resume "$parent" --out "$dst" --work "$cap" --verify-work 100000000000
                  --seconds 3600 --memory-mib 4096 "${options[@]}" )
            printf '%q ' PATH=/nonexistent "${cmd[@]}" > "$out/$name.cmd"
            echo >> "$out/$name.cmd"
            PATH=/nonexistent "${cmd[@]}" > "$out/$name.json"
            cmp "$out/$name.json" "$dst/RESULT.json"
        fi
        audit=$out/$name
        mkdir "$audit"
        cp -- "$dst"/{source.pb,proof.txt} "$audit/"
        report=$dst/RESULT.json
        hist=$dst/HISTORY.tsv
        sha256sum -- "$report" "$hist" "$dst"/{source.pb,proof.txt,discovery.bin} >> "$out/inputs.sha256"
        meta='verified mode fast incremental rounds converged history_sha256 prior'
        prev=$(digest "$parent/proof.txt")
        prior=$(fields "$parent/RESULT.json" lower_bound)
        [[ $(fields "$report" "$meta") == "$(tab true "$mode" true true "$rounds" true "$(digest "$hist")" "$prior")" ]] ||
            die "treatment $name"
        (( $(fields "$report" work) <= cap && $(fields "$report" verify_work) <= 100000000000 )) ||
            die "cap $name"
        rotation=$(dashes "$rot")
        pricing=$(dashes "$probes")
        if [[ $mode == rotate ]]; then
            [[ $(fields "$report" 'selective no_change rotated opening_work') == "$(tab true true 0 0)" &&
               ! -e $dst/PARENT.tsv ]] || die "unexpected exchange $name"
            rotation=$(fields "$report" "$rot")
            if [[ $arm == directional ]]; then
                [[ $(fields "$report" directional) == true ]] || die "missing probes $name"
                pricing=$(fields "$report" "$probes")
            elif grep -q '"directional"' "$report"; then die "unexpected probes $name"; fi
        fi
        awk -F '\t' -v id="$id" -v arm="$arm" -v parent="$prev" -v n="$rounds" '
           BEGIN {OFS=FS}
           $1=="H" { if(++h!=1 || $3!="full" || $9!=1)exit 1 }
           $1=="P" { if(++p!=1 || $2!=0 || $3!=parent)exit 1 }
           $1=="F" { if($2!=f+0 || $6!=1 || $7!=0)exit 1; ++f; print id,arm,$2,$4,$5,$8,$9,$10 }
           END { if(h!=1 || p!=1 || f!=n+1) exit 1 }
        ' "$hist" >> "$out/frames.tsv" || die "lineage $name"
        PATH=/nonexistent "$verify" verify --certificate "$audit" --verify-work 100000000000 \
            --seconds 1200 --memory-mib 4096 > "$audit/checked.json"
        sha=$(digest "$dst/proof.txt")
        pair='verified lower_bound upper_bound'
        identity=$(row "$here/../docs/atg/horizons_intervals.tsv" "$id" | cut -f7,8)
        [[ $(fields "$audit/checked.json" "$pair observations_sha256 reference_sha256 proof_sha256") == \
           "$(tab "$(fields "$report" "$pair")" "$identity" "$sha")" ]] || die "receipt $name"
        if [[ $arm == fast || $mode == rotate ]]; then
            ctl=$runs/growth/$id-base
            cmp "$ctl/proof.txt" "$dst/proof.txt"
            cmp "$ctl/discovery.bin" "$dst/discovery.bin"
            [[ $(trajectory "$ctl") == "$(trajectory "$dst")" ]] || die "divergent prices $name"
        fi
        tab "$id" "$arm" "$(fields "$report" "$keys")" "$rotation" "$pricing" "$prev" "$sha" |
            tee -a "$out/results.tsv"
    done
done
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
