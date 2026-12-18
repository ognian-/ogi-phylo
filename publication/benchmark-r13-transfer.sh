#!/usr/bin/env bash
# Compare native d4 transfer arms on fixed, verified R12 inputs.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-transfer: $*" >&2; exit 1; }
(( $# >= 3 )) || die 'usage: benchmark-r13-transfer.sh BINARY R12 NEW_DIR [dedup combined fast plain reference ...]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
base=$(realpath -e -- "$2")
old=$base/final/install/bin/larch3
[[ -x $bin && -x $old ]] || die 'missing refit binary or archived verifier'
hash() { sha256sum < "$1" | cut -d' ' -f1; }
[[ $(hash "$base/SHA256SUMS") == 58137897e22c5f5701a8d93e93baab5373c8a153536abafaae975bf0a2ccaa31 ]] ||
    die 'unexpected R12 archive'
mkdir -- "$3"
dest=$(realpath -e -- "$3")
shift 3
(( $# )) || set -- dedup combined fast plain
sha256sum -- "$bin" "$base/SHA256SUMS" "$here/bench-json.awk" "$here/benchmark-r13-transfer.sh" > "$dest/inputs.sha256"
pin() {
    local digest
    digest=$(awk -v path="./$1" '$2==path{print $1}' "$base/SHA256SUMS")
    [[ $(hash "$base/$1") == "$digest" ]] || die "input changed $1"
    sha256sum -- "$base/$1" >> "$dest/inputs.sha256"
}
pin final/install/bin/larch3
for d in d4integrated d4late d4combined; do
    for item in RESULT.json source.pb proof.txt discovery.bin; do pin "$d/$item"; done
done
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
limits=(--verify-work 120000000000 --seconds 1200 --memory-mib 4096)
metrics='target_rows donor_rows shared_blocks rows final_rows columns warm basis basis_used awakened pivots scans pricing_work work verify_work peak_bytes elapsed_ns converged limited violations paid lower_bound upper_bound retained_prior'
extra='deduplicate fast duplicate_primitives duplicate_cuts retained_aliases dedup_work full_scans partial_scans priced_rows'
printf 'case\t%s\t%s\tproof_numerator\tproof_denominator\tproof_sha256\n' \
    "${extra// /$'\t'}" "${metrics// /$'\t'}" > "$dest/results.tsv"
# Recheck without access to discovery state or producer JSON. Reduce the
# reported rational by Euclid to compare exactly to the v5 wire fraction.
audit() {
    local id=$1 d=$2 replay=$dest/$1-proof result=$2/RESULT.json v=$dest/$1.verify.json
    local status checked version lb ub obs ref source proof n q a b pn pq hl rem
    mkdir -- "$replay"
    cp -- "$d/source.pb" "$d/proof.txt" "$replay/"
    PATH=/nonexistent "$old" verify --certificate "$replay" "${limits[@]}" > "$v"
    read -r status checked version lb ub obs ref source proof <<< "$(fields "$v" \
        'status verified proof_version lower_bound upper_bound observations_sha256 reference_sha256 source_sha256 proof_sha256')"
    [[ $status == verified && $checked == true && $version == 5 && $ub == 14227 &&
       $obs == 39859f36729feaf0015ecd3ae6c4f5e3c761123ca66c61876fffc5a629cca1e5 &&
       $ref == 8a49321f02d50d6cf184a79fe297595ce6911a50a5e57291b785a47bc621c2d4 &&
       $source == 8960b2d3b58a563650c5ba6364a828ae3524f8e46e7e47a2ec65d54ec401d175 &&
       $proof == $(hash "$d/proof.txt") &&
       $(fields "$result" 'verified lower_bound upper_bound retained_prior') == "true"$'\t'"$lb"$'\t'"$ub"$'\tfalse' ]] ||
        die "replay identity or endpoint mismatch $id"
    read -r n q <<< "$(fields "$result" 'numerator denominator')"
    read -r pn pq hl <<< "$(awk 'NR==1 {
        for(i=1;i<=NF;i++){split($i,p,"="); kv[p[1]]=p[2]}
        print kv["hybrid_numerator"],kv["hybrid_denominator"],kv["hybrid_lower"];exit
    }' "$d/proof.txt")"
    for a in "$n" "$q" "$pn" "$pq"; do [[ $a =~ ^[1-9][0-9]{0,17}$ ]] || die "fraction out of range $id"; done
    a=$n b=$q
    while (( b )); do rem=$((a%b)); a=$b b=$rem; done
    [[ $hl == "$lb" ]] && (( n/a == pn && q/a == pq && pn/pq + (pn%pq != 0) == lb )) ||
        die "proof and reported exact charge differ $id"
    [[ $id != d4combined || $pn/$pq == 1105437376191/100000000 ]] || die 'R12 control differs'
    if [[ $id != d4integrated && $id != d4late ]]; then
        local flags=$'false\tfalse\t0\t0\t0\t0\tNA\tNA\tNA' data
        [[ $id == d4combined ]] || flags=$(fields "$result" "$extra")
        data=$(fields "$result" "$metrics")
        printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$flags" "$data" "$pn" "$pq" "$proof" |
            tee -a "$dest/results.tsv"
    fi
}
for d in d4integrated d4late d4combined; do audit "$d" "$base/$d"; done
for id in "$@"; do
    flags=()
    dedup=false fast=false
    case $id in
        reference) continue ;;
        plain) ;;
        dedup) flags=(--deduplicate); dedup=true ;;
        fast) flags=(--fast); fast=true ;;
        combined) flags=(--deduplicate --fast); dedup=true fast=true ;;
        *) die "unknown arm $id" ;;
    esac
    [[ ! -e $dest/$id ]] || die "duplicate arm $id"
    cmd=("$bin" refit --resume "$base/d4integrated" --donor "$base/d4late" --mode transfer
         --work 400000000000 "${limits[@]}" "${flags[@]}" --out "$dest/$id")
    printf '%q ' env PATH=/nonexistent "${cmd[@]}" > "$dest/$id.cmd"
    echo >> "$dest/$id.cmd"
    PATH=/nonexistent "${cmd[@]}" > "$dest/$id.json"
    cmp "$dest/$id.json" "$dest/$id/RESULT.json"
    parameters=$(fields "$dest/$id.json" 'mode deduplicate fast prior donor_prior target_rows donor_rows shared_blocks dropped_bridges dropped_incidence dropped_cuts dropped_other')
    [[ $parameters == transfer$'\t'"$dedup"$'\t'"$fast"$'\t11054\t11039\t53132\t41924\t964\t0\t0\t0\t0' ]] ||
        die "changed premises or dropped rows $id"
    read -r rows p c w <<< "$(fields "$dest/$id.json" 'rows duplicate_primitives duplicate_cuts dedup_work')"
    (( rows + p + c == 95056 )) || die "row accounting $id"
    if [[ $dedup == true ]]; then
        (( p > 0 && c > 0 && w > 0 )) || die "dedup inactive $id"
    else
        (( p == 0 && c == 0 && w == 0 )) || die "unexpected dedup $id"
    fi
    audit "$id" "$dest/$id"
done
sha256sum -c --quiet "$dest/inputs.sha256"
(cd "$dest" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
