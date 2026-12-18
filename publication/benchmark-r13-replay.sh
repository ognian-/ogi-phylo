#!/usr/bin/env bash
# Replay the extracted R13 receipts. The checked-in interval tables supply
# the prior records and the named observation/reference pins. No old archive,
# discovery checkpoint or producer metadata is needed for this pass.
set -euo pipefail
export LC_ALL=C

die() { echo "benchmark-r13: $*" >&2; exit 1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
digest() { sha256sum -- "$1" | cut -d' ' -f1; }
checksums() { find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum; }

# Check the manifest by recomputing its full, sorted contents. Never pass
# paths from an extracted manifest to a program that could open them.
check_inventory() {
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular entry in receipts'
    find . -type f ! -path ./SHA256SUMS -printf '%P\0' | sort -z > "$tmp/found"
    sort -z "$tmp/expected" | cmp - "$tmp/found" || die 'unexpected or missing files in receipts'
}
expect() { printf '%s\0' "$@" >> "$tmp/expected"; }
row() {
    awk -F '\t' -v id="$2" -v track="${3-}" '
        $1==id && (!track || $2==track) {print; ++n}
        END {if(n!=1) exit 1}' "$1"
}
validate_selection() {
    awk -F '\t' '
        function owner(x) {return x ~ /^[a-zA-Z0-9_][a-zA-Z0-9_.+-]*(\/[a-zA-Z0-9_][a-zA-Z0-9_.+-]*)*$/}
        NR==1 && NF==3 && $1=="case" {next}
        NF!=3 || $1!~/^d([1-9]|10)$/ || seen[$1]++ || !owner($2) || ($3!="-" && !owner($3)) {exit 1}
        END {for(i=1;i<=10;i++) if(seen["d" i]!=1) exit 1}' selection.tsv ||
        die 'expected one valid native and optional second owner per case d1 through d10'
}

# Each retained digest is pinned to the R12 replay table. Cross-check the
# native hash against the R12 register, and the two historical hashes against
# the original interval record. The imported d4 record superseded that table.
load_prior() {
    local saved old_lower old_upper old_gap old_hash old_owner original_hash original_tree original_lower
    saved=$(row "$here/R12.tsv" "$id") || die "missing or duplicate baseline for $id"
    read -r _ tree _ _ baseline _ prior _ _ old_owner prior_hash <<< "$saved"
    saved=$(row "$here/R12-replay.tsv" "$id" native) || die "missing native pin for $id"
    read -r _ _ prior_version old_lower old_upper old_gap old_hash _ saved <<< "$saved"
    [[ $baseline == "$old_lower" && $tree == "$old_upper" && $prior_hash == "$old_hash" &&
       $old_owner == "$saved" && $old_gap == "$((tree-baseline))" && $prior_hash =~ ^[0-9a-f]{64}$ ]] ||
        die "inconsistent R12 native record for $id"
    saved=$(row "$here/../docs/atg/horizons_intervals.tsv" "$id") || die "missing identity for $id"
    read -r _ original_lower original_tree _ _ _ expected_obs expected_ref _ _ _ _ _ _ _ _ original_hash _ <<< "$saved"
    [[ $original_tree == "$tree" && $expected_obs =~ ^[0-9a-f]{64}$ && $expected_ref =~ ^[0-9a-f]{64}$ ]] ||
        die "inconsistent identity or tree for $id"
    retained_track=
    case $id in
        d1|d10) retained_track=historical ;;
        d4) retained_track=imported ;;
    esac
    if [[ -n $retained_track ]]; then
        saved=$(row "$here/R12-replay.tsv" "$id" "$retained_track") || die "missing record pin for $id"
        read -r _ _ other_version old_lower old_upper old_gap other_hash _ <<< "$saved"
        [[ $old_lower == "$prior" && $old_upper == "$tree" && $old_gap == "$((tree-prior))" &&
           $other_hash =~ ^[0-9a-f]{64}$ &&
           ( $retained_track != historical || ( $other_hash == "$original_hash" && $prior == "$original_lower" ) ) ]] ||
            die "inconsistent R12 $retained_track record for $id"
    else
        [[ $baseline == "$prior" ]] || die "unaccounted R12 best for $id"
    fi
}

verify_track() {
    local track=$1 owner=$2 root=$id/$1 flag keys proof part n i report actual expected cost
    local status verified have_lower have_upper ub gap obs ref version producer
    if [[ $mode == audit ]]; then stage_proof "$id" "$track" "$owner"; fi
    expect "$root/checked.json"
    keys='status verified lower_available upper_available lower_bound upper_bound gap observations_sha256 reference_sha256'
    if [[ -f $root/JOIN.txt ]]; then
        flag=--joint
        proof=$root/JOIN.txt
        keys+=' joint_version manifest_sha256 globally_optimal parts sites shared base numerator denominator'
        expect "$proof"
    else
        flag=--certificate
        proof=$root/proof.txt
        keys+=' proof_version proof_sha256 globally_optimal source_sha256 ua_available actual_ua'
        expect "$proof" "$root/source.pb"
        if [[ -f $root/witness.pb ]]; then keys+=' witness_sha256'; expect "$root/witness.pb"; fi
        if [[ -f $root/plan.txt ]]; then keys+=' plan_sha256'; expect "$root/plan.txt"; fi
    fi
    report=$tmp/current.json
    PATH=/nonexistent "$bin" verify "$flag" "$root" --verify-work 120000000000 \
        --seconds 1200 --memory-mib 4096 > "$report"
    actual=$(fields "$report" "$keys")
    read -r status verified have_lower have_upper lb ub gap obs ref version sha _ <<< "$actual"
    [[ $status == verified && $verified == true && $have_lower == true && $have_upper == true &&
       $obs == "$expected_obs" && $ref == "$expected_ref" && $ub == "$tree" &&
       $lb =~ ^(0|[1-9][0-9]{0,5})$ && $lb -le $tree && $gap == "$((tree-lb))" &&
       $sha == "$(digest "$proof")" ]] || die "invalid replay, identity, hash or interval for $root"
    if [[ $flag == --joint ]]; then
        # The native verifier recomputes JOIN.txt including every source,
        # proof and optional witness digest and the unrounded joint charge.
        n=$(fields "$report" parts)
        [[ $n =~ ^[1-9][0-9]*$ && $n -ge 2 ]] || die "bad part count for $root"
        for ((i=0;i<n;++i)); do
            part=$root/part-$i
            expect "$part/source.pb" "$part/proof.txt"
            if [[ -f $part/witness.pb ]]; then expect "$part/witness.pb"; fi
        done
    else
        [[ $(fields "$report" source_sha256) == "$(digest "$root/source.pb")" ]] || die "source hash for $root"
        if [[ -f $root/witness.pb ]]; then
            [[ $(fields "$report" witness_sha256) == "$(digest "$root/witness.pb")" ]] || die "witness hash for $root"
        fi
        if [[ -f $root/plan.txt ]]; then
            [[ $(fields "$report" plan_sha256) == "$(digest "$root/plan.txt")" ]] || die "plan hash for $root"
        fi
    fi
    if [[ $owner == retained ]]; then
        if [[ $track == native ]]; then
            [[ $lb == "$baseline" && $sha == "$prior_hash" && $version == "$prior_version" ]] ||
                die "changed native receipt for $id"
        else
            [[ $lb == "$prior" && $sha == "$other_hash" && $version == "$other_version" ]] ||
                die "changed $track receipt for $id"
        fi
    elif [[ $mode == audit ]]; then
        producer=$(fields "$new/$owner/RESULT.json" 'verified lower_available upper_available lower_bound upper_bound gap')
        [[ $producer == "$(tab true true true "$lb" "$ub" "$gap")" ]] || die "producer mismatch for $root"
    fi
    if [[ $mode == audit ]]; then
        cp -- "$report" "$root/checked.json"
    else
        expected=$(fields "$root/checked.json" "$keys")
        [[ $actual == "$expected" ]] || die "checked.json differs from fresh replay for $root"
        tab "$root" true "$lb" "$ub" "$sha"
    fi
    # Compare recorded work to the recorded verifier report. A newer
    # verifier may meter equivalent proofs differently.
    cost=$(fields "$root/checked.json" verify_work)
    [[ $cost =~ ^[0-9]+$ ]] || die "missing verifier work for $root"
    tab "$id" "$track" "$version" "$lb" "$ub" "$gap" "$sha" "$cost" "$owner" >> "$tmp/replay.tsv"
}

build_register() {
    local mode=$1 id native other track lb sha nlb nsha best tree baseline prior prior_hash prior_version
    local expected_obs expected_ref retained_track other_hash other_version
    validate_selection
    expect selection.tsv register.tsv replay.tsv
    tab case track version lower upper gap proof_sha256 replay_work origin > "$tmp/replay.tsv"
    tab case tree R12_native prior_best R13_native native_gain best_verified native_shortfall certified_gap \
        native_proof native_sha256 > "$tmp/register.tsv"
    for id in d{1..10}; do
        load_prior
        read -r _ native other < <(row selection.tsv "$id")
        verify_track native "$native"
        (( lb >= baseline )) || die "native regression for $id"
        nlb=$lb
        nsha=$sha
        best=$nlb
        if [[ $other != - ]]; then
            track=imported
            if [[ $other == retained ]]; then
                [[ -n $retained_track ]] || die "no retained second track for $id"
                track=$retained_track
            fi
            verify_track "$track" "$other"
            if (( lb > best )); then best=$lb; fi
        fi
        # Never fill a missing proof with the value from an older table.
        (( best >= prior )) || die "no selected proof covers the previous best for $id"
        tab "$id" "$tree" "$baseline" "$prior" "$nlb" "$((nlb-baseline))" "$best" "$((best-nlb))" \
            "$((tree-best))" "$native" "$nsha" >> "$tmp/register.tsv"
        if [[ $mode == audit ]]; then tail -n 1 "$tmp/register.tsv"; fi
    done
}

# The audit script sources these routines to produce the initial table.
if [[ ${BASH_SOURCE[0]} != "$0" ]]; then return 0; fi
(( $# == 2 )) || die 'usage: benchmark-r13-replay.sh BINARY EXTRACTED_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
[[ -x $bin ]] || die 'missing verifier'
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd -- "$2"
if [[ -d receipts ]]; then cd -- receipts; fi
[[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular entry in receipts'
checksums | cmp - SHA256SUMS || die 'incomplete bundle or checksum mismatch'
# An unpublished candidate can be checked before either table is installed.
# Once published, bind the extracted package to both repository copies.
if [[ -f $here/R13.tsv || -f $here/R13-replay.tsv ]]; then
    cmp register.tsv "$here/R13.tsv"
    cmp replay.tsv "$here/R13-replay.tsv"
fi
build_register replay
check_inventory
cmp register.tsv "$tmp/register.tsv"
cmp replay.tsv "$tmp/replay.tsv"
