#!/usr/bin/env bash
# Positive and negative cases on the receipts in larch3-origins.nETEeRzn.
set -euo pipefail
export LC_ALL=C
if [[ $# != 2 ]]; then
    echo "Usage: $0 ORIGINS_JOIN PACKING_DIRECTORY" >&2
    exit 2
fi
join=$(realpath -e -- "$1")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd -- "$2"
run() {
    PATH=/nonexistent "$join" "$1/source.pb" "$1/proof.txt" "$2/source.pb" "$3"
}
for side in left right; do
    other=left
    if [[ $side == left ]]; then other=right; fi
    result=$(run "$side" "$other" "$other/proof.txt")
    echo "$result"
    [[ $result == *"sites=3221 shared=1205 base=3427 numerator=55238549146124 denominator=5000000000 lower=11048" ]]
    if run "$side" "$side" "$side/proof.txt" 2>"$tmp/error"; then exit 1; fi
    grep -Fq 'Incompatible site payments' "$tmp/error"
done
if run left d3-q d3-q/proof.txt 2>"$tmp/error"; then exit 1; fi
grep -Fq 'Different observation or reference systems' "$tmp/error"
sed 's/ hybrid_numerator=34680435371539 / hybrid_numerator=34680435371540 /' right/proof.txt > "$tmp/mutated"
if run left right "$tmp/mutated" 2>"$tmp/error"; then exit 1; fi
grep -Fq 'Expected two fully verified' "$tmp/error"
echo 'Both orderings verified. Repeated payments, unrelated observations and a changed numerator were rejected.'
