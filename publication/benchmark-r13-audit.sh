#!/usr/bin/env bash
# Build the proof-only bundle. SELECTION has three tab-separated fields per
# case. "retained" selects the corresponding R12 receipt. A new owner is
# relative to R13_DIR. "-" omits the second track if native covers the record.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 5 )) || die 'usage: benchmark-r13-audit.sh BINARY R12_DIR R13_DIR NEW_DIR SELECTION.tsv'
bin=$(realpath -e -- "$1")
old=$(realpath -e -- "$2/receipts")
new=$(realpath -e -- "$3")
[[ -x $bin && -d $old && -d $new ]] || die 'missing verifier or archive'
mkdir -- "$4"
out=$(realpath -e -- "$4")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cp -- "$5" "$out/selection.tsv"

copy_file() {
    [[ -f $1 && ! -L $1 ]] || die "missing file or symbolic link: $1"
    cp -- "$1" "$2/"
}
copy_part() {
    mkdir -p -- "$2"
    copy_file "$1/source.pb" "$2"
    copy_file "$1/proof.txt" "$2"
    if [[ -e $1/witness.pb ]]; then copy_file "$1/witness.pb" "$2"; fi
}
stage_proof() {
    local id=$1 track=$2 owner=$3 src dest=$out/$1/$2 part
    if [[ $owner == retained ]]; then
        src=$old/$id/$track
    else
        src=$new/$owner
    fi
    [[ -d $src && $(realpath -e -- "$src") == "$src" ]] || die "invalid owner for $id/$track: $owner"
    if [[ -f $src/JOIN.txt ]]; then
        mkdir -p -- "$dest"
        copy_file "$src/JOIN.txt" "$dest"
        for part in "$src"/part-*; do
            [[ ${part##*/} =~ ^part-(0|[1-9][0-9]*)$ && -d $part && ! -L $part ]] ||
                die "invalid joint part: $part"
            copy_part "$part" "$dest/${part##*/}"
        done
    else
        copy_part "$src" "$dest"
        if [[ -e $src/plan.txt ]]; then copy_file "$src/plan.txt" "$dest"; fi
    fi
}
# The same verifier, identity checks and register logic run again when
# replaying the extracted bundle, without access to either source archive.
cd -- "$out"
build_register audit
cp -- "$tmp/register.tsv" "$tmp/replay.tsv" .
check_inventory
checksums > SHA256SUMS
