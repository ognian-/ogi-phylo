#!/usr/bin/env bash
# Verify the extracted proof bundle with only the native executable.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 LARCH3 EXTRACTED_DIR" >&2; exit 2; }
bin=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
cd -- "$2"
for dir in receipts examples; do (cd "$dir" && sha256sum --quiet -c SHA256SUMS); done
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
replay() {
    local root=$1 flag=--certificate actual expected
    local keys='verified lower_bound upper_bound observations_sha256 reference_sha256'
    if [[ -f $root/JOIN.txt ]]; then
        flag=--joint
        keys+=' manifest_sha256'
    else
        keys+=' source_sha256 proof_sha256'
        if [[ -f $root/witness.pb ]]; then keys+=' witness_sha256'; fi
    fi
    expected=$(fields "$root/checked.json" "$keys")
    actual=$(PATH=/nonexistent "$bin" verify "$flag" "$root" --verify-work 120000000000 \
             --seconds 1200 --memory-mib 4096 | fields - "$keys")
    [[ $actual == "$expected" && $actual == true$'\t'* ]] || { echo "mismatch $root" >&2; exit 1; }
    printf '%s\t%s\n' "$root" "$actual"
}
for id in d{1..10}; do replay "receipts/$id/native"; done
for path in receipts/{d1/historical,d4/imported,d10/historical} examples/{joint,lower,control,founders}; do
    replay "$path"
done
