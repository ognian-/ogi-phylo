#!/usr/bin/env bash
# Cohort and four-cycle checks on either longer path. Use the matching
# extended or tail output of benchmark-r14-prices.sh, without another fit.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-prices-follow: $*" >&2; exit 1; }
(( $# >= 4 && $# <= 5 )) || die 'usage: benchmark-r14-prices-follow.sh R13_DIR R14_DIR PRICE_DIR extended|tail [CPU]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
p=$(realpath -e -- "$3")
taskset -cp "${5:-6}" $$ >/dev/null
extra3=()
extra4=()
case $4 in
    extended)
        dest=additional
        catalog=more
        owner=more
        before=8
        last=12
        ;;
    tail)
        dest=tail
        catalog=tail
        owner=incremental
        before=12
        last=14
        extra3=(offset=12 "$e/growth/d3-tail/HISTORY.tsv")
        extra4=(offset=10 "$e/growth/d4-tail/HISTORY.tsv")
        ;;
    *) die 'expected extended or tail';;
esac
cd -- "$p/$dest"
sha256sum --quiet -c SHA256SUMS analysis-inputs.sha256
# This script reopens the histories to recover the weights. Require the exact
# same inputs as the preceding C++ analysis, even on archived data.
for id in d3 d4; do
    [[ $(awk -F '\t' -v id="$id" -v owner="$owner" '$1==id && $2==owner {print $17}' runs.tsv) == \
       "$e/growth/$id-$catalog/HISTORY.tsv" ]] || die "unexpected final history for $id"
done
matcher=$here/benchmark-r14-prices-exchange.awk
{
    printf 'case\tstep\tremove\tamount_n\td\tpartner\tavailable_n\tadd1\tadd2\n'
    awk -f "$matcher" -v id=d3 -v last="$last" \
        role=birth payments.tsv role=catalog "$e/growth/d3-$catalog/HISTORY.tsv" \
        role=mass incoming=1 generated=0 offset=1 "$s/prices/1/HISTORY.tsv" \
        offset=2 "$s/prices/2/HISTORY.tsv" offset=3 "$s/prices/3/HISTORY.tsv" \
        generated=1 offset=4 "$s/d3-tail/HISTORY.tsv" \
        incoming=0 offset=6 "$e/growth/d3-base/HISTORY.tsv" \
        offset=8 "$e/growth/d3-more/HISTORY.tsv" "${extra3[@]}"
    awk -f "$matcher" -v id=d4 -v last=$((last-2)) \
        role=birth payments.tsv role=catalog "$e/growth/d4-$catalog/HISTORY.tsv" \
        role=mass incoming=0 generated=1 offset=0 "$s/d4/long/HISTORY.tsv" \
        offset=4 "$e/growth/d4-base/HISTORY.tsv" \
        offset=6 "$e/growth/d4-more/HISTORY.tsv" "${extra4[@]}"
} > exchanges.tsv
# Old admissions first paid during this extension have no direct payment
# anywhere in the earlier trajectory, including at the previous endpoint.
awk -F '\t' -v last="$last" -v before="$before" '
    BEGIN{OFS="\t"}
    $4>0 && NR>1 {
        k=$1
        if(k!="d3" && k!="d4")exit 1
        if(length($7)!=last+1-(k=="d4"?2:0))exit 1
        n[k]++
        active=substr($7,length($7),1)=="1"
        h[k]+=active
        j[k]+=$5>$4&&active
        old=k=="d3"?before:(before-2)
        t[k]+=$4<=old && $5>old
        u[k]+=$4<=old&&$5>old&&active
    }
    END{
        print "case","cohort","paid_end","delayed_paid_end","old_first_in_extension","old_first_in_extension_paid_end"
        for(i=3;i<=4;++i){
            k="d" i
            if(!n[k])exit 1
            print k,n[k],h[k],j[k],t[k],u[k]
        }
    }' payments.tsv > follow.tsv
reports=(follow.tsv exchanges.tsv)
checks=("$here/benchmark-r14-prices-follow.sh" "$matcher")
if [[ $dest == tail ]]; then
    pair=$here/benchmark-r14-prices-pair.awk
    awk -v complements=complements.tsv -f "$pair" covers.tsv "$e/growth/d4-tail/HISTORY.tsv" > pair.tsv
    reports+=(pair.tsv complements.tsv)
    checks+=("$pair")
fi
sha256sum "${checks[@]}" "${reports[@]}" > follow.sha256
cat follow.tsv exchanges.tsv
if [[ $dest == tail ]]; then cat pair.tsv; fi
