#!/usr/bin/env bash
# Independent replay of the incidence, forecast and paid projection interventions.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 || $# == 3 )) || die 'usage: benchmark-r16-extra.sh BINARY BUNDLE_ROOT [R16_ARCHIVE]'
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
for name in d{3,4}-{1-all,2-all,4-all,4-direct,4-first} d1-{direct,attack-near,near,all} \
    d4-{direct,attack-near} compact-{new,repeat}-paid compact-new-long-{fixed,stagger} \
    compact-repeat-{tail,explore}{,-fixed} ablate-{compact-new-long-stagger,compact-repeat-tail,compact-repeat-explore} \
    d3-supplement d10-one48 d10-single-{123,127,176,184,196,211}; do
    id=${name%%-*}
    case "$id" in ablate|compact) id=d10;; esac
    read -r _ _ tree _ _ _ obs ref _ < <(row "$here/../docs/atg/horizons_intervals.tsv" "$id")
    if $create; then
        case "$name" in
            d3-supplement) src=$new/depth/supplement/run;;
            d10-one48) src=$new/one48;;
            d10-single-*) src=$new/projections/compact-repeat-explore/run;;
            d1-*) src=$new/forecast/${name#*-}/run;;
            d4-direct|d4-attack-near) src=$new/forecast/d4/${name#*-}/run;;
            d[34]-*) src=$new/depth/$id/${name#*-}/run;;
            *) src=$new/projections/${name#ablate-}/run;;
        esac
        proof=$src/proof.txt
        report=$src/RESULT.json
        if [[ $name == d10-single-* ]]; then
            proof=$new/projections/single/bonus/compact-repeat-explore-row-${name##*-}.txt
            report=${proof%.txt}.json
        elif [[ $name == ablate-* ]]; then
            proof=$new/projections/bonus48/bonus/${name#ablate-}.txt
            report=${proof%.txt}.json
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
if [[ -f $here/R16-extra.tsv ]]; then cmp extra.tsv "$here/R16-extra.tsv"; fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
