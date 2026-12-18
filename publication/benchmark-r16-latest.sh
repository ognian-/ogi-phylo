#!/usr/bin/env bash
# Secondary comparison after the campaign. Leave the preregistered R15
# qualification tables intact. No certificate, tree or proof is imported.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r16-latest: $*" >&2; exit 1; }
(( $# == 3 )) || die 'usage: benchmark-r16-latest.sh R16.tsv R15_TARGET_COLLECT_DIR NEW_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
latest=$(realpath -e -- "$1")
report=$(realpath -e -- "$2")
pins=$here/benchmark-r16-release.tsv
[[ $(sha256sum < "$pins" | cut -d' ' -f1) == 1af7ae891f55d7c2564f7183afedfdb9451d0c18c33f5f9cbe084aa5d6a67374 ]] || die 'wrong baseline'
(
    cd -- "$report"
    [[ -z $(find . ! -type d ! -type f -print -quit) ]] || die 'nonregular report'
    find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 -r sha256sum | cmp - SHA256SUMS ||
        die 'changed report'
    cmp -- "$pins" benchmark-r16-release.tsv
)
mkdir -- "$3"
cd -- "$3"
sha256sum "$pins" "$latest" "$report"/{runs.tsv,gates.tsv,summary.tsv,SHA256SUMS} > inputs.sha256
cp -- "$pins" baseline.tsv
cp -- "$latest" register.tsv
cp -- "$report/runs.tsv" runs.tsv
cp -- "$here/benchmark-r16-latest.sh" .
awk -F '\t' '
BEGIN {
    OFS="\t"
    print "case","trial","status","literal","lower","R15_tree_miss","R16_tree_miss","R15_native_miss","R16_native_miss","R15_strongest_miss","R16_strongest_miss","new_tree_miss","new_native_miss","new_strongest_miss","R15_both","R16_both" > "trials.tsv"
}
function fail(x){invalid=1;print "latest: " FILENAME ":" FNR ": " x > "/dev/stderr";exit 1}
function miss(x){return x>0?x:0}
function gate(v){return v ? "PASS" : "FAIL"}
function flag(c,hits){return (attempts[c] ? gate(attempts[c]==hits) : "MISSING")}
FILENAME==ARGV[1] {
    if(FNR==1)next
    c=$1; order[++n]=c; src[c]=$3; obs[c]=$9; ref[c]=$10
    tree[c]=ot[c]=$6; strong[c]=os[c]=$7; native[c]=on[c]=$8
    attempts[c]=good[c]=treehits[c]=nativehits[c]=stronghits[c]=oldboth[c]=newboth[c]=0
    next
}
FILENAME==ARGV[2] {
    if(FNR==1){
        if($1!="case"||$2!="tree"||$5!="R16_native"||$7!="best_verified")fail("expected R16 register")
        next
    }
    c=$1
    if(NF!=11||c=="Startmat"||!(c in tree)||seen[c]++)fail("unknown or repeated case")
    for(j=2;j<=9;j++)if($j!~/^(0|[1-9][0-9]*)$/)fail("invalid score")
    if($3!=on[c]||$4!=os[c]||$2>ot[c]||$5<$3||$7<$4||$7<$5||$2<$7||
       $6!=$5-$3||$8!=$7-$5||$9!=$2-$7||!length($10)||length($11)!=64||$11~/[^0-9a-f]/)fail("inconsistent register")
    tree[c]=$2; native[c]=$5; strong[c]=$7
    next
}
FNR==1 {
    for(j=1;j<=NF;j++)col[$j]=j
    width=NF
    if($1!="case"||$2!="trial"||$12!="tree_target"||$13!="lower_target"||$14!="native_target"||
       $15!="status"||$16!="tree"||$18!="lower"||$26!="both")fail("unexpected launch schema")
    next
}
{
    c=$1
    if(NF!=width||!(c in tree)||trials[$2]++||$12!=ot[c]||$13!=os[c]||$14!=on[c]||
       $(col["source_sha256"])!=src[c]||$(col["observations_sha256"])!=obs[c]||$(col["reference_sha256"])!=ref[c])fail("wrong target, identity or repeated launch")
    ++attempts[c];++total
    if($15!="bounded"&&$15!="optimal"){
        if($16!="-"||$18!="-"||$26!="FAIL")fail("unverified scores")
        print c,$2,$15,"-","-","-","-","-","-","-","-","-","-","-","FAIL","FAIL" >"trials.tsv"
        next
    }
    if($16!~/^[0-9]+$/||$18!~/^[0-9]+$/||$18>tree[c]||$16<strong[c])fail("contradictory verified endpoint")
    x=miss($16-ot[c]);y=miss($16-tree[c])
    a=miss(on[c]-$18);b=miss(native[c]-$18)
    p=miss(os[c]-$18);q=miss(strong[c]-$18)
    if($23!=gate(!x)||$24!=gate(!p)||$25!=gate(!a)||$26!=gate(!x&&!p))fail("inconsistent R15 gate")
    if(!good[c]||$16<best_tree[c])best_tree[c]=$16
    if(!good[c]||$18>best_lower[c])best_lower[c]=$18
    ++good[c];++valid
    oldboth[c]+=(!x&&!p);newboth[c]+=(!y&&!q)
    treehits[c]+=(!y);nativehits[c]+=(!b);stronghits[c]+=(!q)
    print c,$2,$15,$16,$18,x,y,a,b,p,q,y-x,b-a,q-p,gate(!x&&!p),gate(!y&&!q) >"trials.tsv"
}
END {
    if(invalid)exit 1
    if(n!=11||!total)fail("missing pins or runs")
    print "case","R15_tree","R16_tree","tree_gain","R15_native","R16_native","native_gain","R15_strongest","R16_strongest","strongest_gain","attempts","verified","best_literal","best_lower","tree_miss","native_miss","strongest_miss","extra_tree_miss","extra_native_miss","extra_strongest_miss","R16_tree_gate","R16_native_gate","R16_strongest_gate","R15_both","R16_both" >"latest.tsv"
    for(i=1;i<=n;++i){
        c=order[i]
        if(c!="Startmat"&&!seen[c])fail("missing " c)
        if(ot[c]!=tree[c])++dt
        if(on[c]!=native[c])++dn
        if(os[c]!=strong[c])++ds
        if(attempts[c])++cases
        if(flag(c,oldboth[c])=="PASS")++oldpass
        if(flag(c,newboth[c])=="PASS")++newpass
        t=l=y=b=q=dy=db=dq="-"
        if(good[c]){
            t=best_tree[c];l=best_lower[c]
            y=miss(t-tree[c]);b=miss(native[c]-l);q=miss(strong[c]-l)
            dy=y-miss(t-ot[c]);db=b-miss(on[c]-l);dq=q-miss(os[c]-l)
        }
        print c,ot[c],tree[c],ot[c]-tree[c],on[c],native[c],native[c]-on[c],os[c],strong[c],strong[c]-os[c],attempts[c],good[c],t,l,y,b,q,dy,db,dq,flag(c,treehits[c]),flag(c,nativehits[c]),flag(c,stronghits[c]),flag(c,oldboth[c]),flag(c,newboth[c]) >"latest.tsv"
    }
    print "cases","attempts","verified","improved_trees","improved_native","improved_strongest","R15_both_cases","R16_both_cases" >"summary.tsv"
    print cases,total,valid+0,dt+0,dn+0,ds+0,oldpass+0,newpass+0 >"summary.tsv"
}' baseline.tsv register.tsv runs.tsv
sha256sum --quiet -c inputs.sha256
sha256sum *.tsv benchmark-r16-latest.sh inputs.sha256 >SHA256SUMS
cat latest.tsv summary.tsv
