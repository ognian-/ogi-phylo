#!/usr/bin/env bash
# Compare the warm trials on exactly the first R17 launch's checked tree.
# The list also supplies the warm candidates for the native register.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
controls() {
    local arm id
    for id in d1 d3 d4; do
        for arm in early challenger; do tab "$id" "$id-screen-$arm" "screen/$id-$arm"; done
    done
    for arm in start-{classic,early,challenger} challenge depth {basis,rows}-{ordinary,depth}; do
        tab d1 "d1-$arm" "d1/$arm/run"
    done
    for arm in challenger challenger-{plain,proof,plain-proof,two{1..4}}; do
        tab d3 "d3-$arm" "d3/$arm/run"
    done
    tab d3 d3-pass40 recovery/checked/resume-check/run/certificate
    for arm in 5 6 7; do tab d4 "d4-control-$arm" "depth/control/step-$arm"; done
    for arm in d{1,3,4}-original d4-crossing; do
        tab "${arm%%-*}" "$arm" "depth/$arm/run/certificate"
    done
    for arm in {ordinary,participation}-{0,50}; do
        tab d10 "d10-restore-$arm" "restore/controls/$arm/run"
    done
    for arm in ordinary bundle; do tab d10 "d10-$arm" "bundle/paired/$arm/run"; done
}
if [[ $# == 1 && $1 == list ]]; then controls; exit 0; fi
(( $# == 2 || $# == 3 )) || die 'usage: benchmark-r18-extra.sh BINARY BUNDLE_ROOT [R18_ARCHIVE]'
bin=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")/extra
[[ -x $bin && -f $bin && ! -L $out ]] || die 'bad verifier or bundle'
pin=$here/benchmark-r18-release.tsv
[[ $(digest "$pin") == 76bce575585353c42c2925ad3b53ed37cd42b8a98ab6aa367f2ab43f4c98c7dc ]] ||
    die 'unexpected R18 inputs'
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
controls > "$tmp/list"
create=false
if (( $# == 3 )); then
    create=true
    new=$(realpath -e -- "$3")
    while read -r id name path; do
        src=$new/$path
        [[ $(realpath -e -- "$src") == "$src" ]] || die "unsafe or missing $path"
        for file in "$src"/{source.pb,proof.txt,RESULT.json}; do
            [[ -f $file && -s $file && ! -L $file ]] || die "missing or nonregular input $file"
        done
    done < "$tmp/list"
    mkdir -- "$out"
fi
cd -- "$out"
if ! $create; then
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular control file'
    checksums | cmp - SHA256SUMS || die 'control checksum mismatch'
fi
expect extra.tsv
tab case experiment lower upper proof_sha256 verify_work > "$tmp/table"
while read -r id name path; do
    read -r _ _ _ _ _ tree _ _ obs ref < <(row "$pin" "$id")
    literal=$(row "$here/R17-cold-runs.tsv" "$id" | cut -f57)
    if $create; then
        mkdir -- "$name"
        cp --no-dereference -- "$new/$path"/{source.pb,proof.txt} "$name/"
        [[ -z $(find "$name" ! -type d ! -type f -print -quit) ]] || die 'nonregular proof'
    fi
    expect "$name"/{proof.txt,source.pb}
    [[ $(digest "$name/source.pb") == "$literal" ]] || die "wrong R17 witness for $name"
    env -i PATH=/nonexistent LC_ALL=C "$bin" verify --certificate "$name" \
        --verify-work 120000000000 --seconds 1200 --memory-mib 4096 > "$tmp/report" < /dev/null
    proof=$(digest "$name/proof.txt")
    common='verified lower_available upper_available upper_bound observations_sha256 reference_sha256 proof_sha256 source_sha256'
    [[ $(fields "$tmp/report" "status $common") == \
       "$(tab verified true true true "$tree" "$obs" "$ref" "$proof" "$literal")" ]] || die "$name proof identity"
    lower=$(fields "$tmp/report" lower_bound)
    [[ $lower =~ ^(0|[1-9][0-9]{0,5})$ && $lower -le $tree &&
       $(fields "$tmp/report" gap) == "$((tree-lower))" ]] || die "$name interval"
    if $create; then
        keys="$common lower_bound gap proof_version"
        [[ $(fields "$new/$path/RESULT.json" "$keys") == "$(fields "$tmp/report" "$keys")" ]] ||
            die "$name producer mismatch"
    fi
    tab "$id" "$name" "$lower" "$tree" "$proof" "$(fields "$tmp/report" verify_work)" | tee -a "$tmp/table"
done < "$tmp/list"
if $create; then cp "$tmp/table" extra.tsv; else cmp "$tmp/table" extra.tsv; fi
if [[ -f $here/R18-extra.tsv ]]; then cmp extra.tsv "$here/R18-extra.tsv"; fi
check_inventory
if $create; then checksums > SHA256SUMS; fi
