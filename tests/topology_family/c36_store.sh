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
case "$cmd" in
    pack)
        cd "$input"
        pack temporal temporal "t$n"
        pack replies replies
        gzip -dc "replies/B$n/vectors.tsv.gz" | compress vectors.tsv.zst
        pack enrichment enrichment
        pack distance distance
        zstd -tq --long=28 "$output"/*.zst
        ;;
    extract)
        cd "$output"
        shift 4
        if (( $#==0 ));then set -- temporal distance replies enrichment;fi
        for part in "$@";do
            zstd -dcq --long=28 "$input/$part.tar.zst" | tar -xf -
            if [[ $part == replies ]];then
                zstd -dcq --long=28 "$input/vectors.tsv.zst" | gzip -n -1 > "replies/B$n/vectors.tsv.gz"
                (cd "replies/B$n"
                 awk 'NR>1 {print $3"  "$1}' ../reply-sources.tsv | sha256sum --quiet -c -)
            fi
        done
        ;;
    *) exit 2 ;;
esac
