#!/usr/bin/env bash
# Check the actual restart inputs and separately replay each completed
# solution. A proof bundle does not require discovery.bin to verify.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r13-replay.sh"
(( $# == 3 )) || die 'usage: benchmark-r16-resume.sh LARCH3 R15_ARCHIVE R16_ARCHIVE'
bin=$(realpath -e -- "$1")
old=$(realpath -e -- "$2")
root=$(realpath -e -- "$3")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
check() {
    PATH=/nonexistent "$bin" verify "$1" "$2" --verify-work 120000000000 --seconds 1200 --memory-mib 8192
}
tab name case bank prior_lower lower gain tree phases winner seconds elapsed_ns work verify_work prior_sha256 state_sha256 proof_sha256
for name in extend-d{1,3,4,6,7,8,10} second-d7 resume-d10 repeat-warm; do
    case "$name" in
        extend-*) id=${name#*-}; bank=cold; in=$root/cold/$id/solution/certificate;;
        second-d7) id=d7; bank=extend-d7; in=$root/$bank/certificate;;
        resume-d10) id=d10; bank=compact-new; in=$old/d10/main/$bank/seed;;
        repeat-warm) id=d10; bank=compact-repeat; in=$old/d10/main/$bank/seed;;
    esac
    out=$root/$name
    [[ $(< "$out.code") == 0 ]] || die "unsuccessful restart $name"
    check --certificate "$in" > "$tmp/prior"
    check --solution "$out" > "$tmp/after"
    cmp "$out/RESULT.json" "$tmp/after"
    cmp "$out.json" "$tmp/after"
    cmp "$out.checked" "$tmp/after"
    cmp "$in/source.pb" "$out/witness.pb"
    cmp "$in/proof.txt" "$out/evidence/proof.txt"
    cmp "$in/discovery.bin" "$out/evidence/discovery.bin"
    read -r _ _ src _ _ _ _ _ obs ref < <(row "$here/benchmark-r16-release.tsv" "$id")
    prior=$(digest "$in/proof.txt")
    oldkeys='verified lower_available observations_sha256 reference_sha256 proof_sha256'
    [[ $(fields "$tmp/prior" "$oldkeys") == "$(tab true true "$obs" "$ref" "$prior")" ]] || die "wrong input $name"
    newkeys='verified observations_sha256 reference_sha256 source_sha256 evidence_proof_sha256'
    [[ $(fields "$tmp/after" "$newkeys") == "$(tab true "$obs" "$ref" "$src" "$prior")" ]] || die "wrong identity $name"
    [[ $(fields "$out/RUN.json" 'profile resume optimized') == "$(tab frontier true false)" ]] || die "not a restart $name"
    before=$(fields "$tmp/prior" lower_bound)
    after=$(fields "$tmp/after" lower_bound)
    (( after >= before )) || die "lost a verified endpoint $name"
    cost=$(fields "$out/RUN.json" 'proof_stages winner seconds elapsed_ns work verify_work')
    tab "$name" "$id" "$bank" "$before" "$after" "$((after-before))" "$(fields "$tmp/after" witness_total)" \
        "$cost" "$prior" "$(digest "$in/discovery.bin")" "$(digest "$out/certificate/proof.txt")"
done
