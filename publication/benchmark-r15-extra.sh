#!/usr/bin/env bash
# Independent replay of the pricing and fixed-charge interventions.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 3 )) || die 'usage: benchmark-r15-extra.sh BINARY BUNDLE_ROOT [R15_ARCHIVE]'
bin=$(realpath -e -- "$1")
bundle=$(realpath -e -- "$2")
create=false
if (( $# == 3 )); then
    new=$(realpath -e -- "$3")
    mkdir -- "$bundle/extra"
    create=true
fi
cd -- "$bundle/extra"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if ! $create; then
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular extra file'
    checksums | cmp - SHA256SUMS || die 'extra checksum mismatch'
fi
expect extra.tsv
tab case experiment lower upper proof_sha256 verify_work > "$tmp/table"
for name in fixed raised frozen fast4 carry carry-{first,direct,displaced,joint,spectral}; do
    id=d4
    case $name in fixed|raised) id=d10;; esac
    read -r _ _ tree _ _ _ obs ref _ < <(row "$here/../docs/atg/horizons_intervals.tsv" "$id")
    if $create; then
        if [[ $id == d4 ]]; then
            src=$new/growth/d4-$name
            proof=$src/proof.txt
            report=$src/RESULT.json
        else
            src=$new/d10/main/compact-new/run
            proof=$new/operands/blind/$name.txt
            report=$new/operands/blind/$name.json
        fi
        mkdir "$name"
        cp --no-dereference -- "$src/source.pb" "$name/"
        cp --no-dereference -- "$proof" "$name/proof.txt"
        [[ -z $(find "$name" ! -type d ! -type f -print -quit) ]] || die 'nonregular input'
    fi
    expect "$name"/{proof.txt,source.pb}
    PATH=/nonexistent "$bin" verify --certificate "$name" --verify-work 100000000000 --seconds 1200 --memory-mib 4096 > "$tmp/report"
    sha=$(digest "$name/proof.txt")
    common='verified upper_bound observations_sha256 reference_sha256 proof_sha256 source_sha256'
    [[ $(fields "$tmp/report" "$common") == "$(tab true "$tree" "$obs" "$ref" "$sha" "$(digest "$name/source.pb")")" ]] || die "$name proof identity"
    lower=$(fields "$tmp/report" lower_bound)
    if $create; then
        [[ $(fields "$report" 'verified lower_bound upper_bound') == "$(tab true "$lower" "$tree")" ]] || die "$name producer mismatch"
    fi
    tab "$id" "$name" "$lower" "$tree" "$sha" "$(fields "$tmp/report" verify_work)" | tee -a "$tmp/table"
done
if $create; then cp "$tmp/table" extra.tsv; else cmp "$tmp/table" extra.tsv; fi
if [[ -f $here/R15-extra.tsv ]]; then cmp extra.tsv "$here/R15-extra.tsv"; fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
