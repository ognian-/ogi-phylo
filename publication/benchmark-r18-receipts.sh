#!/usr/bin/env bash
# Build the best native register and retain the independent historical,
# imported and prepared proofs. Two arguments replay a fresh extraction.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 4 || $# == 5 )) ||
    die 'usage: benchmark-r18-receipts.sh BINARY BUNDLE_ROOT [R17_ARCHIVE R18_ARCHIVE [SELECTION.tsv]]'
bin=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")/receipts
[[ -x $bin && -f $bin && ! -L $out ]] || die 'bad verifier or bundle'
pin=$here/benchmark-r18-release.tsv
[[ $(digest "$pin") == 76bce575585353c42c2925ad3b53ed37cd42b8a98ab6aa367f2ab43f4c98c7dc ]] ||
    die 'unexpected R18 inputs'
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# Keep the older receipt on ties. A candidate is only a nomination.
# verify_track below independently recomputes every selected interval.
select_native() {
    local id baseline trial candidate value tree upper owner other checked lo hi lower
    "$here/benchmark-r18-extra.sh" list > "$tmp/controls"
    tab case native other
    for id in d{1..10}; do
        read -r _ _ _ _ _ tree _ baseline _ < <(row "$pin" "$id")
        owner=retained
        other=-
        case $id in d1|d4|d10) other=retained;; esac
        {
            awk -F '\t' -v k="$id" '$1==k{print $3}' "$tmp/controls"
            for trial in cold repeat; do
                if [[ -f $new/$trial/$id/solution/certificate/RESULT.json ]]; then
                    echo "$trial/$id/solution/certificate"
                fi
            done
        } > "$tmp/candidates"
        while read -r candidate; do
            value=$(fields "$new/$candidate/RESULT.json" 'verified lower_available upper_available lower_bound upper_bound')
            read -r checked lo hi lower upper <<< "$value"
            [[ $checked == true && $lo == true && $hi == true && $lower =~ ^[0-9]+$ ]] ||
                die "incomplete nomination $candidate"
            if [[ $upper == "$tree" && $lower -gt $baseline ]]; then
                owner=$candidate
                baseline=$lower
            fi
        done < "$tmp/candidates"
        tab "$id" "$owner" "$other"
    done
}

mode=replay
if (( $# >= 4 )); then
    mode=audit
    old=$(realpath -e -- "$3/receipts")
    new=$(realpath -e -- "$4")
    if (( $# == 5 )); then
        cp -- "$5" "$tmp/selection"
    else
        select_native > "$tmp/selection"
    fi
    mkdir -- "$out"
    mv -- "$tmp/selection" "$out/selection.tsv"
fi

stage_proof() {
    local src=$new/$3 dest=$out/$1/$2 file
    if [[ $3 == retained ]]; then src=$old/$1/$2; fi
    [[ -d $src && $(realpath -e -- "$src") == "$src" ]] || die "unsafe or missing receipt $1/$2"
    mkdir -p -- "$dest"
    for file in proof.txt source.pb witness.pb plan.txt; do
        if [[ $file == witness.pb || $file == plan.txt ]]; then
            [[ -e $src/$file ]] || continue
        fi
        [[ -s $src/$file && -f $src/$file && ! -L $src/$file ]] || die "missing or nonregular $file"
        cp --no-dereference -- "$src/$file" "$dest/"
    done
    [[ -z $(find "$dest" ! -type d ! -type f -print -quit) ]] || die 'nonregular proof file'
}
cd -- "$out"
if [[ $mode == replay ]]; then
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular receipt'
    checksums | cmp - SHA256SUMS || die 'incomplete bundle or checksum mismatch'
fi
validate_selection
expect selection.tsv register.tsv replay.tsv
tab case track version lower upper gap proof_sha256 replay_work origin > "$tmp/replay.tsv"
tab case tree R17_native prior_best R18_native native_gain best_verified native_shortfall certified_gap native_proof native_sha256 > "$tmp/register.tsv"
for id in d{1..10}; do
    read -r _ _ _ _ _ tree prior baseline expected_obs expected_ref < <(row "$pin" "$id")
    read -r _ ub _ _ prior_native _ prior_best _ _ origin digest17 < <(row "$here/R17.tsv" "$id")
    read -r _ _ prior_version pin_lb pin_ub pin_gap prior_hash _ pin_origin < <(row "$here/R17-replay.tsv" "$id" native)
    [[ $ub == "$tree" && $prior_native == "$baseline" && $prior_best == "$prior" &&
       $baseline == "$pin_lb" && $tree == "$pin_ub" && $prior_hash == "$digest17" &&
       $pin_gap == "$((tree-baseline))" && $pin_origin == "$origin" ]] || die "R17 native pin $id"
    read -r _ native other < <(row selection.tsv "$id")
    verify_track native "$native"
    (( lb >= baseline )) || die "native regression $id"
    nlb=$lb
    nsha=$sha
    best=$lb
    if (( prior > baseline )); then
        [[ $other == retained ]] || die "missing second receipt for $id"
        case $id in
            d1|d10) track=historical;;
            d4) track=imported;;
            *) die "unknown second receipt $id";;
        esac
        read -r _ _ other_version pin_lb pin_ub pin_gap other_hash _ < <(row "$here/R17-replay.tsv" "$id" "$track")
        [[ $prior == "$pin_lb" && $tree == "$pin_ub" && $pin_gap == "$((tree-prior))" ]] || die "R17 second pin $id"
        verify_track "$track" retained
        if (( lb > best )); then best=$lb; fi
    else
        [[ $other == - ]] || die "unexpected second receipt $id"
    fi
    (( best >= prior )) || die "no receipt for prior best $id"
    tab "$id" "$tree" "$baseline" "$prior" "$nlb" "$((nlb-baseline))" "$best" "$((best-nlb))" \
        "$((tree-best))" "$native" "$nsha" >> "$tmp/register.tsv"
    if [[ $mode == audit ]]; then tail -1 "$tmp/register.tsv"; fi
done

# The prepared two-donor tree remains a separate comparison for Startmat.
id=Startmat
read -r _ _ _ _ _ tree prior _ expected_obs expected_ref < <(row "$pin" "$id")
read -r _ _ other_version pin_lb pin_ub pin_gap other_hash _ < <(row "$here/R17-replay.tsv" "$id" prepared)
[[ $prior == "$pin_lb" && $tree == "$pin_ub" && $pin_gap == "$((tree-prior))" ]] || die 'R17 prepared pin'
verify_track prepared retained
[[ $(digest Startmat/prepared/witness.pb) == bf9eef054968992bd9b2b398eff964f016f0098786551d17295255cd19dd343b &&
   $(fields Startmat/prepared/checked.json actual_ua) == 1 ]] || die 'prepared Startmat witness mismatch'
if [[ $mode == audit ]]; then
    cp -- "$tmp/register.tsv" "$tmp/replay.tsv" .
    checksums > SHA256SUMS
else
    cmp register.tsv "$tmp/register.tsv"
    cmp replay.tsv "$tmp/replay.tsv"
fi
check_inventory
if [[ -f $here/R18.tsv || -f $here/R18-replay.tsv ]]; then
    cmp register.tsv "$here/R18.tsv"
    cmp replay.tsv "$here/R18-replay.tsv"
fi
