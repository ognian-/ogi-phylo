#!/usr/bin/env bash
# Audit exchanges on the two recorded growth paths. No solver calls.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo "usage: $0 R13_DIR R14_DIR PRICE_DIR" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
p=$(realpath -e -- "$3")
cd -- "$p"
sha256sum --quiet -c analysis-inputs.sha256
for step in 5 7; do
    seq=$s/d3-tail
    if ((step==7)); then seq=$e/growth/d3-base; fi
    cmp <(sed '$d' "d3-$step/HISTORY.tsv") \
        <(awk -F '\t' '$1=="F" && $2==2 {exit} {print}' "$seq/HISTORY.tsv")
done
{
    printf 'case\tstep\tremove\tamount_n\td\tpartner\tavailable_n\tadd1\tadd2\n'
    awk -f "$here/benchmark-r14-prices-exchange.awk" -v id=d3 -v last=8 \
        role=birth payments.tsv role=catalog "$e/growth/d3-base/HISTORY.tsv" \
        role=mass incoming=1 generated=0 offset=1 "$s/prices/1/HISTORY.tsv" \
        offset=2 "$s/prices/2/HISTORY.tsv" offset=3 "$s/prices/3/HISTORY.tsv" \
        generated=1 offset=4 "$s/d3-tail/HISTORY.tsv" \
        incoming=0 offset=6 "$e/growth/d3-base/HISTORY.tsv"
    awk -f "$here/benchmark-r14-prices-exchange.awk" -v id=d4 -v last=6 \
        role=birth payments.tsv role=catalog "$e/growth/d4-base/HISTORY.tsv" \
        role=mass incoming=0 generated=1 offset=0 "$s/d4/long/HISTORY.tsv" \
        offset=4 "$e/growth/d4-base/HISTORY.tsv"
} > exchanges.tsv
awk -F '\t' '$1=="d3" && $3=="p28784" {
    if($6!="p28457" || $8!="p130" || $9!="p142" || $7<$4 || $2!=6+n)exit 1
    ++n
} END{if(n!=3)exit 1}' exchanges.tsv
sha256sum exchanges.tsv "$here"/benchmark-r14-prices-exchange.{sh,awk} > exchange.sha256
cat exchanges.tsv
