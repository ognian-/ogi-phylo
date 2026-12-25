#!/usr/bin/env bash
# Keep the raw grants and chart. Two bulky derived tables have native
# regeneration and individual checksums. Recompress vectors losslessly.
set -euo pipefail
export LC_ALL=C
cmd=$1 n=$2
input=$(realpath -e "$3")
mkdir -p "$4"
output=$(realpath -e "$4")
compress() { zstd -q --long=27 -12 -T2 -o "$output/$1"; }
pack() {
    local name=$1
    shift
    find "$@" \( -type f ! -executable ! -name '*.cpp' -o -type l \) \
        ! -path 'enrichment/packed.tsv' ! -path 'enrichment/endpoints.tsv' \
        ! -path "replies/B$n/vectors.tsv.gz" -print0 | sort -z |
        tar --null --no-recursion -cf - -T - | compress "$name.tar.zst"
}
cd "$input"
case "$cmd" in
    temporal) pack temporal temporal "t$n" ;;
    enrichment|distance) pack "$cmd" "$cmd" ;;
    replies)
        pack replies replies
        gzip -dc "replies/B$n/vectors.tsv.gz" | compress vectors.tsv.zst
        gzip -dc "replies/B$n/vectors.tsv.gz" | cmp - <(zstd -dcq --long=28 "$output/vectors.tsv.zst")
        ;;
    *) exit 2 ;;
esac
zstd -dcq --long=28 "$output/$cmd.tar.zst" | tar -df -
