#!/usr/bin/env bash
# Historical controls only. Never feed an archived row or proof into a cold trial.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
if [[ $# != 3 ]]; then
    echo "Usage: $0 LARCH3 OGI_PHYLO_RESULTS NEW_DIRECTORY" >&2
    exit 2
fi
binary=$(realpath -e -- "$1")
archive=$(realpath -e -- "$2")
out=$3
historical=$here/../docs/atg/horizons_intervals.tsv
native=$here/ACTIVATION.tsv
r11=$archive/larch3-activation.r4byyuCr
mkdir -- "$out"
sha256sum -- "$binary" "$historical" "$native" > "$out/inputs.sha256"
printf 'case\tcontrol\tLB\tUB\tUA\tversion\tverify_work\tproof_sha256\tsource_file_sha256\n' > "$out/results.tmp"
row() {
    awk -F '\t' -v id="$d" '$1==id { print; n++ } END { exit n!=1 }' "$1"
}
replay() {
    local label=$1 source=$2 proof=$3 expected=$4 expected_source=$5
    local prefix=$out/$d-$label result ok lb ub actual format obs ref hash src work
    local keys='verified lower_bound upper_bound actual_ua proof_version observations_sha256 reference_sha256 proof_sha256 source_sha256 verify_work'
    sha256sum -- "$source" "$proof" >> "$out/inputs.sha256"
    PATH=/nonexistent "$binary" verify --source "$source" --proof "$proof" \
        --memory-mib 4096 --verify-work 120000000000 --seconds 1200 > "$prefix.json"
    result=$(awk -v keys="$keys" -f "$here/bench-json.awk" "$prefix.json")
    IFS=$'\t' read -r ok lb ub actual format obs ref hash src work <<< "$result"
    [[ $ok == true && $actual == "${h[4]}" && $obs == "${h[6]}" && $ref == "${h[7]}" &&
       $hash == "$expected" && $src == "$expected_source" ]] || return 1
    case $label in
        tree) [[ $ub == "${h[2]}" ]] ;;
        retained) [[ $lb == "${n[5]}" && $ub == "${n[1]}" ]] ;;
        *) [[ $lb == "${h[1]}" && $format == "${h[5]}" ]] ;;
    esac
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$d" "$label" "$lb" "$ub" "$actual" "$format" "$work" "$hash" "$src" >> "$out/results.tmp"
}
for d in d1 d3 d4 d10; do
    record=$(row "$historical")
    IFS=$'\t' read -ra h <<< "$record"
    record=$(row "$native")
    IFS=$'\t' read -ra n <<< "$record"
    [[ ${h[1]} == "${n[2]}" && ${h[2]} == "${n[1]}" && ${h[21]} == all_topologies &&
       ${h[22]} == unit_free_internal_fixed_reference_ua ]]
    lower=$archive/${h[10]}
    tree=$archive/${h[11]}
    retained=$r11/${n[10]}
    replay historical "$lower/source.pb" "$lower/proof.txt" "${h[16]}" "${h[19]}"
    replay tree "$tree/source.pb" "$tree/proof.txt" "${h[17]}" "${h[20]}"
    sha=$(sha256sum -- "$retained/source.pb")
    replay retained "$retained/source.pb" "$retained/proof.txt" "${n[11]}" "${sha%% *}"
    if [[ ${h[5]} == 5 ]]; then
        # Keep every inequality, including rounded cuts. Remove only the final residue bonus.
        raw=$out/$d-no-bonus.txt
        sed -E '/^topology_certify /{
            s/ hybrid_prime=[0-9]+/ hybrid_prime=0/
            s/ hybrid_extra_numerator=[0-9]+/ hybrid_extra_numerator=0/
            s/ hybrid_extra_denominator=[0-9]+/ hybrid_extra_denominator=1/
        }' "$lower/proof.txt" > "$raw"
        grep -q '^topology_certify .* hybrid_prime=0 .*hybrid_extra_numerator=0 hybrid_extra_denominator=1' "$raw"
        sha=$(sha256sum -- "$raw")
        [[ ${sha%% *} != "${h[16]}" ]]
        replay no_bonus "$lower/source.pb" "$raw" "${sha%% *}" "${h[19]}"
    fi
    # Same observations are insufficient to transplant an attainment proof.
    if PATH=/nonexistent "$binary" verify --source "$retained/source.pb" --proof "$lower/proof.txt" \
        --memory-mib 4096 --verify-work 120000000000 --seconds 1200 \
        > "$out/$d-negative.json" 2> "$out/$d-negative.err"; then
        echo "Unexpected cross-source acceptance on $d" >&2
        exit 1
    fi
    grep -Fq 'Source production pin differs' "$out/$d-negative.err"
done
sha256sum --quiet -c "$out/inputs.sha256"
mv -- "$out/results.tmp" "$out/results.tsv"
