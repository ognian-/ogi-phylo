#!/usr/bin/env bash
# The install-time proof verifier is independent of these packaging tests.
# Exercise replay against a damaged file and against plausible, re-hashed
# replacements from other cases or arms. Always work on private copies.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 2 )) || die 'usage: benchmark-r15-reject.test.sh BINARY EXTRACTED_ROOT'
bin=$(realpath -e -- "$1")
bundle=$(realpath -e -- "$2")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd -- "$tmp"
for dir in receipts examples; do
    [[ -d $bundle/$dir && -z $(find "$bundle/$dir" ! -type d ! -type f -print -quit) ]] ||
        die "expected a regular $dir directory"
    cp -R --reflink=auto -- "$bundle/$dir" .
    (cd "$dir" && checksums | cmp - SHA256SUMS)
done
reject() {
    local group=$1 title=$2 expected=$3
    if "$here/benchmark-r15-$group.sh" "$bin" "$tmp" > "$tmp/out" 2> "$tmp/err"; then
        die "unexpected acceptance of $title"
    fi
    if ! grep -Fq -- "$expected" "$tmp/err"; then
        cat "$tmp/err" >&2
        die "wrong failure for $title"
    fi
    echo "rejected $title"
}

printf x >> receipts/d1/native/proof.txt
reject receipts 'changed proof bytes' 'checksum mismatch'
mv receipts/d1/native damaged
cp -R --reflink=auto receipts/d2/native receipts/d1/native
(cd receipts && checksums > SHA256SUMS)
reject receipts 'valid d2 certificate substituted for d1' 'invalid replay, identity, hash or interval for d1/native'

# The example arms have the same observation and reference hashes, so
# swapping two complete, valid trees can pass native identity checks.
mv examples/control-single saved-single
mv examples/founders-protected examples/control-single
mv saved-single examples/founders-protected
(cd examples && checksums > SHA256SUMS)
reject examples 'interchanged Startmat witnesses' 'example ledger changed'
