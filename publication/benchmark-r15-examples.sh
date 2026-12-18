#!/usr/bin/env bash
# Independent replay of the warm optimizer arms and d4 menu controls.
# The separate Startmat lower bound uses the same fixed reference.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 4 )) || die 'usage: benchmark-r15-examples.sh BINARY BUNDLE_ROOT [R14_ARCHIVE R15_ARCHIVE]'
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
    checksums | cmp - SHA256SUMS || die 'example checksum mismatch'
fi
expect examples.tsv
tab example lower upper observations_sha256 reference_sha256 proof_sha256 witness_sha256 > "$tmp/table"
for name in lower control-single control-protected founders-protected pair incidence shape no-shape direct spectral late14 late19 late21; do
    founder=false
    if [[ $name == lower || $name == control-* || $name == founders-* ]]; then
        founder=true
        read -r _ _ _ obs ref _ < <(row "$here/R14-examples.tsv" lower)
    else
        read -r _ _ tree _ _ _ obs ref _ < <(row "$here/../docs/atg/horizons_intervals.tsv" d4)
    fi
    if $create; then
        proof=proof.txt
        case $name in
            lower) src=$old/examples/lower;;
            control-*|founders-*) src=$new/founder/$name-proof/proof;;
            direct|spectral) src=$new/forecast/next-d4-1-$name/run;;
            late14) src=$new/growth/d4-more; proof=$new/prices/late/replace/14.txt;;
            late*) src=$new/growth/d4-more; proof=$new/prices/late/verifier/${name#late}.txt;;
            *) src=$new/prices/$name/run;;
        esac
        mkdir "$name"
        cp --no-dereference -- "$src/source.pb" "$name/"
        if [[ $proof != /* ]]; then proof=$src/$proof; fi
        cp --no-dereference -- "$proof" "$name/proof.txt"
        if $founder && [[ $name != lower ]]; then cp --no-dereference -- "$src/witness.pb" "$name/"; fi
        [[ -z $(find "$name" ! -type d ! -type f -print -quit) ]] || die 'nonregular example file'
    fi
    expect "$name"/{proof.txt,source.pb}
    PATH=/nonexistent "$bin" verify --certificate "$name" --verify-work 120000000000 --seconds 1200 --memory-mib 4096 > "$tmp/report"
    sha=$(digest "$name/proof.txt")
    common='verified observations_sha256 reference_sha256 proof_sha256 source_sha256'
    [[ $(fields "$tmp/report" "$common") == "$(tab true "$obs" "$ref" "$sha" "$(digest "$name/source.pb")")" ]] || die "$name proof identity"
    lower=$(fields "$tmp/report" lower_bound)
    upper=$(fields "$tmp/report" upper_bound)
    witness=-
    if $founder; then
        ua=$(fields "$tmp/report" actual_ua)
        if [[ $name == lower ]]; then
            [[ $ua == 2 && $upper == 59532 && $lower == 52783 &&
               $sha == "$(row "$here/R14-examples.tsv" lower | cut -f6)" ]] || die 'Startmat bound'
        else
            expect "$name/witness.pb"
            witness=$(digest "$name/witness.pb")
            [[ $ua == 1 && $lower == 48615 && $upper -le 59531 &&
               $(fields "$tmp/report" witness_sha256) == "$witness" ]] || die "$name tree"
            if $create; then
                [[ $(digest "$new/founder/$name/run/witness.pb") == "$witness" ]] || die "$name optimizer result"
            fi
        fi
    elif [[ $name == late* ]]; then
        [[ $upper == "$tree" && $lower == 11049 ]] || die "$name restricted d4 endpoint"
        if $create; then
            if [[ $name == late14 ]]; then
                pin=$(fields "$new/prices/late/replace/replay.json" proof_sha256)
            else
                pin=$(row "$new/prices/late/replay.tsv" "${name#late}" | cut -f8)
            fi
            [[ $pin == "$sha" ]] || die "$name restricted proof mismatch"
        fi
    else
        [[ $upper == "$tree" && $lower == 11047 ]] || die "$name d4 endpoint"
    fi
    if $create && [[ $name != lower ]]; then
        [[ $(fields "$src/RESULT.json" 'verified lower_bound upper_bound') == "$(tab true "$lower" "$upper")" ]] ||
            die "$name producer mismatch"
    fi
    tab "$name" "$lower" "$upper" "$obs" "$ref" "$sha" "$witness" | tee -a "$tmp/table"
done
if $create; then
    cp "$tmp/table" examples.tsv
else
    cmp "$tmp/table" examples.tsv || die 'example ledger changed'
fi
if [[ -f $here/R15-examples.tsv ]]; then
    cmp examples.tsv "$here/R15-examples.tsv" || die 'example ledger disagrees with R15'
fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
