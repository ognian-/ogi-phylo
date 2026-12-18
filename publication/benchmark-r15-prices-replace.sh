#!/usr/bin/env bash
# Replace a new positive incidence with a weaker old incidence of no
# greater load. The old bank includes only the rows before frame one.
set -euo pipefail
export LC_ALL=C
(( $# >= 3 && $# <= 4 )) || { echo "usage: $0 R14_DIR R15_DIR PRICE_DIR [CPU]" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
r=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
p=$(realpath -e -- "$3")
taskset -cp "${4:-12}" $$ >/dev/null
cd "$p/late"
sha256sum --quiet -c SHA256SUMS inputs.sha256
mkdir replace
cd replace
bin=$r/final/install/bin/larch3
d=$e/growth/d4-more
h=$d/HISTORY.tsv
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
sha256sum "$bin" "$here/benchmark-r15-prices-replace.sh" "$d"/{HISTORY.tsv,source.pb} \
    ../ranked.tsv ../alternate.tsv ../verifier/21.txt > inputs.sha256
awk -F '\t' 'BEGIN{OFS="\t"}
    role=="n"{if($1~/^p/){n[$1]=$2;rhs[$1]=$3};next}
    role=="new"&&$1=="R"&&$4 in n{
        if($2!=4||$5!=3||$8!=1||$9~/:-/)exit 1
        m=split($9,v,",")
        for(i=1;i<=m;++i)cell[$4,v[i]]=1
    }
    role=="old"&&$1=="R"&&$2==-1&&$5==3&&$8==1{
        if($9~/:-/)exit 1
        m=split($9,v,",")
        for(k in n){
            if(best[k]>=$7)continue
            for(i=1;i<=m;++i)if(!((k SUBSEP v[i]) in cell))break
            if(i>m){best[k]=$7;id[k]=$4}
        }
    }
    END{
        for(k in n){
            if(!(k in id)||rhs[k]<=best[k])exit 1
            print (rhs[k]-best[k])*n[k],k,n[k],rhs[k],best[k],id[k]
        }
    }' role=n ../ranked.tsv role=new "$h" role=old "$h" | sort -t $'\t' -k1,1n -k2,2 > order
{ printf 'loss_n\ttarget\tmass_n\trhs\told_rhs\told_row\n'; cat order; } > substitutions.tsv
awk '
function fail(){invalid=1;exit 1}
function gcd(a,b, c){while(b){c=a%b;a=b;b=c}return a}
role=="weight"{
    if($1=="observed"){n[$2]=$3;den=$4}
    next
}
role=="order"{
    if(1206600435-loss-$1>11048*den){
        if($3!=n[$2]||$6 in edits)fail()
        ++swaps;loss+=$1
        replacement[$2]=$6
        edits[$6]=$3
        if($6 in n)++merge
    }
    ++seen
    next
}
role=="history"{
    if($1=="M"&&$2==4)key[++size]=$4
    if($1=="R"&&$4 in edits){
        if($2!=-1||$5!=3||$8!=1||$6!=$7)fail()
        label[$4]=$11;rhs[$4]=$7
    }
    next
}
FNR==1{
    total=1206600435-loss
    if(swaps!=7||seen!=21||merge!=1||total<=11048*den)fail()
    g=gcd(total,den)
    for(i=1;i<=NF;i++){
        if($i~/^hybrid_rows=/)$i="hybrid_rows=" (substr($i,13)-merge)
        if($i~/^hybrid_numerator=/)$i=sprintf("hybrid_numerator=%.0f",total/g)
        if($i~/^hybrid_denominator=/)$i=sprintf("hybrid_denominator=%.0f",den/g)
    }
    printf "%d\t%.0f\t%.0f\n",seen-swaps,total,den > "charge.tsv"
}
$1=="topology_certify_hybrid"{
    if($3!="ordinal=" (at+0))fail()
    if($6!="n=0"){
        k=key[++paid]
        if($6!="n=" n[k] || $7!="d=" den)fail()
        if(k in edits)$6="n=" (n[k]+edits[k])
        if(k in replacement){
            x=replacement[k]
            if($4!="kind=m"||!(x in label))fail()
            if(x in n){++removed;first=at;++at;next}
            $5="index=" rhs[x]; $8="terms=" label[x]
        }
    }
    if($4=="kind=g"&&removed){
        terms=split(substr($8,7),a,",")
        for(i=1;i<=terms;i++)if(a[i]+0>=first)fail()
    }
    $3="ordinal=" nextid++;++at
}
{print}
END{if(invalid||paid!=size||removed!=merge||nextid!=at-removed)exit 1}
' role=weight ../alternate.tsv role=order order role=history "$h" role=proof ../verifier/21.txt > 14.txt
PATH=/nonexistent "$bin" verify --source "$d/source.pb" --proof "$PWD/14.txt" \
    --memory-mib 4096 --verify-work 100000000000 --seconds 1200 > replay.json
[[ $(fields replay.json verified) == true && $(fields replay.json lower_bound) == 11049 &&
   $(fields replay.json proof_sha256) == "$(sha256sum < 14.txt | cut -d' ' -f1)" &&
   $(fields replay.json source_sha256) == "$(sha256sum < "$d/source.pb" | cut -d' ' -f1)" ]]
sha256sum --quiet -c inputs.sha256
sha256sum inputs.sha256 order substitutions.tsv 14.txt charge.tsv replay.json > SHA256SUMS
cat charge.tsv replay.json
