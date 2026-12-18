#!/usr/bin/env bash
# Independent replay of the three Startmat arms, their common lower bound,
# and the d4 exchange attempts. Keep these out of the endpoint selection.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 4 )) || die 'usage: benchmark-r14-examples.sh BINARY BUNDLE_ROOT [R13_ARCHIVE R14_ARCHIVE]'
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
tab example lower upper observations_sha256 reference_sha256 proof_sha256 witness_sha256 plan_sha256 > "$tmp/table"
cases=(lower single diverse live forced forced-back safe)
if $create; then
    if [[ $(fields "$new/rotation/safe/RESULT.json" rotated) == 1 ]]; then cases+=(safe-back); fi
elif [[ -d safe-back ]]; then cases+=(safe-back); fi
for name in "${cases[@]}"; do
    founder=false
    if [[ $name == lower || $name == single || $name == diverse || $name == live ]]; then
        founder=true
        read -r _ _ _ obs ref _ < <(row "$here/R13-examples.tsv" single)
    else
        read -r _ _ tree _ _ _ obs ref _ < <(row "$here/../docs/atg/horizons_intervals.tsv" d4)
    fi
    if $create; then
        case $name in
            lower) src=$old/examples/lower;;
            single|diverse|live) src=$new/founder/$name-replay/proof;;
            *) src=$new/rotation/$name;;
        esac
        mkdir "$name"
        cp --no-dereference -- "$src"/{source.pb,proof.txt} "$name/"
        for file in witness.pb plan.txt; do
            if [[ -f $src/$file ]]; then cp --no-dereference -- "$src/$file" "$name/"; fi
        done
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
    plan=-
    if $founder; then
        ua=$(fields "$tmp/report" actual_ua)
        if [[ $name == lower ]]; then
            [[ $ua == 2 && $upper == 59532 && $lower == 52783 &&
               $sha == "$(row "$here/R13-examples.tsv" lower | cut -f6)" ]] || die 'Startmat bound'
        else
            expect "$name/witness.pb"
            witness=$(digest "$name/witness.pb")
            [[ $ua == 1 && $lower == 48615 && $upper -le 59531 &&
               $(fields "$tmp/report" witness_sha256) == "$witness" ]] || die "$name tree"
            if $create; then
                [[ $(fields "$new/founder/$name-replay/checked.json" 'upper_bound witness_sha256') == "$(tab "$upper" "$witness")" &&
                   $(digest "$new/founder/$name/run/witness.pb") == "$witness" &&
                   $(row "$new/founder/$name-replay/summary.tsv" "$name" | cut -f1-3) == "$(tab "$name" "$upper" "$ua")" ]] ||
                    die "$name optimizer output"
            fi
        fi
    else
        [[ $upper == "$tree" ]] || die "$name upper endpoint"
        if [[ -f $name/plan.txt ]]; then
            expect "$name/plan.txt"
            plan=$(digest "$name/plan.txt")
            [[ $(fields "$tmp/report" plan_sha256) == "$plan" ]] || die "$name PLAN identity"
        fi
        [[ $name != forced || $plan != - ]] || die 'missing acquired PLAN'
        if $create; then
            [[ $(fields "$src/RESULT.json" 'verified lower_bound upper_bound') == "$(tab true "$lower" "$upper")" ]] || die "$name rotation output"
        fi
    fi
    tab "$name" "$lower" "$upper" "$obs" "$ref" "$sha" "$witness" "$plan" | tee -a "$tmp/table"
done
if $create; then
    cp "$tmp/table" examples.tsv
else
    cmp "$tmp/table" examples.tsv || die 'example ledger changed'
fi
if [[ -f $here/R14-examples.tsv ]]; then
    cmp examples.tsv "$here/R14-examples.tsv" || die 'example ledger disagrees with R14'
fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
