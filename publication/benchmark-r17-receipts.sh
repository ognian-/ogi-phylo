#!/usr/bin/env bash
# Package checked native and assisted endpoints, or repeat the independent
# replay from a clean extraction. Each proof must cover the selected tree.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
# Share the audited standalone verifier, scalar JSON reader and inventory
# checks. R17 supplies fresh baseline pins and a separate register.
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 5 )) || die 'usage: benchmark-r17-receipts.sh LARCH3 BUNDLE_ROOT [R16_ARCHIVE R17_ARCHIVE SELECTION.tsv]'
bin=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")/receipts
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mode=replay
if (( $# == 5 )); then
    mode=audit
    old=$(realpath -e -- "$3/receipts")
    new=$(realpath -e -- "$4")
    mkdir -- "$out"
    cp -- "$5" "$out/selection.tsv"
fi

stage_part() {
    local src=$1 dest=$2
    mkdir -p -- "$dest"
    cp --no-dereference -- "$src"/{proof.txt,source.pb} "$dest/"
    if [[ -f $src/witness.pb ]]; then cp --no-dereference -- "$src/witness.pb" "$dest/"; fi
}
stage_proof() {
    local id=$1 track=$2 owner=$3 src=$new/$3 dest=$out/$1/$2 part
    if [[ $owner == retained ]]; then src=$old/$id/$track; fi
    if [[ $id == Startmat && $track == prepared ]]; then
        src=${OGI_RESULTS:-$HOME/github/ogi-phylo-results}/atg-ab.AcpRA1PF/proofs/Startmat/lower
    fi
    [[ -d $src && $(realpath -e -- "$src") == "$src" ]] || die "unsafe or missing receipt $id/$track"
    if [[ -f $src/JOIN.txt ]]; then
        mkdir -p -- "$dest"
        cp --no-dereference -- "$src/JOIN.txt" "$dest/"
        for part in "$src"/part-*; do
            [[ ${part##*/} =~ ^part-[0-9]+$ && -d $part && ! -L $part ]] || die 'bad part'
            stage_part "$part" "$dest/${part##*/}"
        done
    else
        stage_part "$src" "$dest"
        if [[ -f $src/plan.txt ]]; then cp --no-dereference -- "$src/plan.txt" "$dest/"; fi
    fi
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
tab case tree R16_native prior_best R17_native native_gain best_verified native_shortfall certified_gap native_proof native_sha256 > "$tmp/register.tsv"
for id in d{1..10}; do
    # Bind tree, observation and reference to the original archive. Upgrade
    # both tracks to the latest published receipts before checking gains.
    load_prior
    saved=$(row "$here/R16.tsv" "$id")
    read -r _ ub _ _ prior_native _ prior_best _ _ origin digest16 <<< "$saved"
    [[ $ub == "$tree" && $prior_native -ge $baseline && $prior_best -ge $prior ]] || die "inconsistent R16 baseline $id"
    baseline=$prior_native
    prior=$prior_best
    saved=$(row "$here/R16-replay.tsv" "$id" native)
    read -r _ _ prior_version pin_lb pin_ub pin_gap prior_hash _ pin_origin <<< "$saved"
    [[ $baseline == "$pin_lb" && $tree == "$pin_ub" && $prior_hash == "$digest16" &&
       $pin_gap == "$((tree-baseline))" && $pin_origin == "$origin" ]] || die "R16 native pin $id"
    if [[ -n $retained_track ]]; then
        saved=$(row "$here/R16-replay.tsv" "$id" "$retained_track")
        read -r _ _ other_version pin_lb pin_ub pin_gap other_hash _ <<< "$saved"
        [[ $prior == "$pin_lb" && $tree == "$pin_ub" && $pin_gap == "$((tree-prior))" ]] || die "R16 second pin $id"
    fi
    choice=$(row selection.tsv "$id")
    read -r _ native other <<< "$choice"
    verify_track native "$native"
    (( lb >= baseline )) || die "native regression $id"
    nlb=$lb
    nsha=$sha
    best=$lb
    if [[ $other != - ]]; then
        track=imported
        if [[ $other == retained ]]; then
            [[ -n $retained_track ]] || die "no second pin for $id"
            track=$retained_track
        fi
        verify_track "$track" "$other"
        if (( lb > best )); then best=$lb; fi
    fi
    (( best >= prior )) || die "no receipt for prior best $id"
    tab "$id" "$tree" "$baseline" "$prior" "$nlb" "$((nlb-baseline))" "$best" "$((best-nlb))" \
        "$((tree-best))" "$native" "$nsha" >> "$tmp/register.tsv"
    if [[ $mode == audit ]]; then tail -1 "$tmp/register.tsv"; fi
done
# Keep the historical two-donor Startmat witness out of the native
# d1-d10 register. Include it in the same standalone replay bundle.
id=Startmat
read -r _ _ _ _ _ tree prior _ expected_obs expected_ref < <(row "$here/benchmark-r17-release.tsv" "$id")
other_version=4
other_hash=410302b3c80083f89c716c04f7ae206278482950600d3227b24efd9aa1566ec3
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
if [[ -f $here/R17.tsv || -f $here/R17-replay.tsv ]]; then
    cmp register.tsv "$here/R17.tsv"
    cmp replay.tsv "$here/R17-replay.tsv"
fi
