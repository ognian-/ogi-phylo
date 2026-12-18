#!/usr/bin/env bash
# Portable warm optimizer comparisons, separate original Startmat lower
# bound, acquired d4 partition and a genuine two-part joint receipt.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-examples: $*" >&2; exit 1; }
(( $# == 2 || $# == 4 )) || die 'usage: benchmark-r13-examples.sh BINARY BUNDLE_ROOT [R12_DIR R13_DIR]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
bin=$(realpath -e -- "$1")
bundle=$(realpath -e -- "$2")
create=false
if (( $# == 4 )); then
    old=$(realpath -e -- "$3")
    new=$(realpath -e -- "$4")
    mkdir -- "$bundle/examples"
    create=true
fi
cd -- "$bundle/examples"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if ! $create; then
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular example file'
    checksums | cmp - SHA256SUMS || die 'example bundle checksum mismatch'
fi
expect examples.tsv
tab example lower upper observations_sha256 reference_sha256 proof_sha256 witness_sha256 > "$tmp/table"
startobs=d3546abc251dcf8e9619a4111544120e9f74f8efce585a6fdcdff8e9af30c65b
startref=cda82fbabbb49c02998325494f1f32c8a004ef3d3a99d277389fafdcca5ab7cc
for name in lower single diverse all rotated joint; do
    flag=--certificate
    proof=proof.txt
    obs=$startobs
    ref=$startref
    lower=48615
    ua=1
    case $name in
        lower) lower=52783; upper=59532; ua=2;;
        single) upper=59487;;
        diverse) upper=59493;;
        all) upper=59500;;
        rotated|joint)
            read -r _ _ upper _ _ _ obs ref _ < <(row "$here/../docs/atg/horizons_intervals.tsv" d4)
            lower=11016
            ua=
            if [[ $name == joint ]]; then flag=--joint; proof=JOIN.txt; lower=11054; fi;;
    esac
    if $create; then
        case $name in
            lower) src=$old/examples/lower;;
            single|diverse) src=$new/startmat/leader-replay/$name;;
            all) src=$new/startmat/all-replay/all;;
            rotated) src=$new/d4/rotated;;
            joint) src=$new/panel/d4/ab;;
        esac
        mkdir "$name"
        cp -- "$src/$proof" "$name/"
        if [[ $name == joint ]]; then
            for i in 0 1; do
                mkdir "$name/part-$i"
                cp -- "$src/part-$i"/{proof.txt,source.pb} "$name/part-$i/"
            done
        else
            cp -- "$src/source.pb" "$name/"
            for file in witness.pb plan.txt; do
                if [[ -f $src/$file ]]; then cp -- "$src/$file" "$name/"; fi
            done
        fi
    fi
    expect "$name/$proof"
    PATH=/nonexistent "$bin" verify "$flag" "$name" --verify-work 120000000000 --seconds 1200 --memory-mib 4096 > "$tmp/report"
    common='verified lower_bound upper_bound observations_sha256 reference_sha256'
    [[ $(fields "$tmp/report" "$common") == "$(tab true "$lower" "$upper" "$obs" "$ref")" ]] || die "$name endpoint or identity"
    sha=$(digest "$name/$proof")
    witness=-
    if [[ $name == joint ]]; then
        expect "$name"/part-{0,1}/{proof.txt,source.pb}
        [[ $(fields "$tmp/report" 'manifest_sha256 parts') == "$(tab "$sha" 2)" ]] || die 'joint identity'
    else
        expect "$name/source.pb"
        [[ $(fields "$tmp/report" proof_sha256) == "$sha" ]] || die "$name proof"
        if [[ $name == rotated ]]; then expect "$name/plan.txt"; fi
        if [[ -n $ua ]]; then
            [[ $(fields "$tmp/report" actual_ua) == "$ua" ]] || die "$name UA"
            if [[ $name != lower ]]; then
                expect "$name/witness.pb"
                witness=$(digest "$name/witness.pb")
                [[ $(fields "$tmp/report" witness_sha256) == "$witness" ]] || die "$name witness"
            fi
        fi
    fi
    tab "$name" "$lower" "$upper" "$obs" "$ref" "$sha" "$witness" | tee -a "$tmp/table"
done
if $create; then cp "$tmp/table" examples.tsv; else cmp "$tmp/table" examples.tsv; fi
if [[ -f $here/R13-examples.tsv ]]; then cmp examples.tsv "$here/R13-examples.tsv"; fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
