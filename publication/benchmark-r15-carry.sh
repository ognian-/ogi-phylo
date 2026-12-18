#!/usr/bin/env bash
# Apply the unchanged four 64-row nomination rules to a bank made
# without intermediate fits. No input from any continuation required.
set -euo pipefail
export LC_ALL=C
(( $# == 4 )) || { echo 'usage: benchmark-r15-carry.sh NOMINATE FROZEN_DIR EXPANDED_BANK NEW_DIR' >&2; exit 1; }
planner=$(realpath -e -- "$1")
frozen=$(realpath -e -- "$2")
expanded=$(realpath -e -- "$3")
mkdir "$4"
cd "$4"
sha256sum -- "$planner" "$frozen"/{BANK1,HISTORY.tsv} "$expanded" > inputs.sha256
read -r tag sites cols weights old cuts extra < "$frozen/BANK1"
read -r label n m w total k extra2 < "$expanded"
[[ "$tag $sites $cols $weights $cuts" == "$label $n $m $w $k" &&
   $tag == BANK1 && -z $extra$extra2 && $total -gt $((old+64)) ]]
awk -v start="$old" -v end="$total" '
    BEGIN {OFS="\t"}
    function pairs(   j,s) {
        if(NF!=4+2*$4) exit 1
        for(j=5;j<=NF;j+=2) s=s (j==5?"":",") $j ":" $(j+1)
        return s
    }
    $1=="R" {if(++r>start&&r<=end) {rhs[r]=$2;d[r]=$3;terms[r]=pairs()}}
    $1=="P" && ++p>start {
        if($2!=3||rhs[p]!=$3||d[p]!=1) exit 1
        print "R",1,0,"p" (p-1),3,$3,rhs[p],1,terms[p],"-",pairs()
    }
    END {if(p!=end) exit 1}
' "$expanded" > BATCH.tsv
"$planner" "$frozen/HISTORY.tsv" BATCH.tsv
head -64 BATCH.tsv | cut -f4 > first.txt
for arm in first direct displaced joint spectral; do
    awk -v start="$old" -v end="$total" '
        NR==FNR {if ($1!~/^p[0-9]+$/)exit 1; keep[substr($1,2)+1]=1;next}
        $1=="BANK1" {$5=start+64}
        $1=="R" && ++r>start && r<=end {if(!(r in keep)) next; ++nr}
        $1=="P" && ++p>start {if(!(p in keep)) next; ++np}
        {print}
        END {if(nr!=64||np!=64||length(keep)!=64) exit 1}
    ' "$arm.txt" "$expanded" > "$arm.bank"
done
sha256sum --quiet -c inputs.sha256
sha256sum -- *.bank *.txt *.tsv inputs.sha256 > SHA256SUMS
