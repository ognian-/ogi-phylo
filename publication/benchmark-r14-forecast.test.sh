#!/usr/bin/env bash
# Synthetic reader and forecast tests. No phylogenetic proof is claimed.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if (( $# == 1 )); then run=$(realpath -e -- "$1")
else
    run=$tmp/forecast
    "${CXX:-g++}" -std=c++20 -Wall -Wextra -Wpedantic -O2 "$here/benchmark-r14-forecast.cpp" -o "$run"
fi
fixture(){
    awk -v dataset="$1" -v change="${2:-0}" '
    function pay(row) {print "M",t,0,row,1,1}
    BEGIN {
        OFS="\t"
        print "H",1,"full",dataset,"ref",70,12,0,1
        print "P",0,"proof",71,8,1
        print "B",0,0,70,1,"5,6"
        for(j=0;j<5;j++)print "R",-1,0,"p"j,4,j,1,1,j":1","-","-"
        print "R",-1,0,"p5",4,5,2,2,"0:2","-","-"
        print "R",-1,0,"p6",2,0,0,1,"5:1,70:-1","-","-"
        print "R",-1,0,"p7",3,1,1,1,"70:1","-","-"
        print "R",-1,0,"g0",14,2,1,1,"2:1,3:1","p2:1,p3:1","-"
        print "M",-1,0,"p0",1,1
        for(t=0;t<3;t++){
            print "F",t,9+t,3,7,1,0,(t?6:4),2,(t?3:2),1
            if (t==0){pay("p0");pay("g0")}
            if (t==1){
                print "R",1,0,"p8",4,8,1,1,"4:1,5:1","-","-"
                pay("p1");pay("p2");pay("p8")
            }
            if (t==2){
                print "R",2,0,"p9",4,9,1,1,(change?"10:1,11:1":"8:1,9:1"),"-","-"
                pay("p5");pay("p3");pay(change?"p9":"p4")
            }
            for(j=0;j<=70;j++) {
                used=(t==0?j==0||j==2||j==3:(t==1?j==1||j==2||j==4||j==5:j==0||j==3||(change?j==10||j==11:j==4)))
                print "D",t,0,j,(j==t?"4607182418800017408":"0"),(j==70||used?0:2)
            }
        }
        print "E",3
    }'
}
printf 'old\td1\tr13\tgrowth\t%s/old.tsv\nheld\td3\tr14\tgrowth\t%s/held.tsv\n' "$tmp" "$tmp" >"$tmp/roster.tsv"
fixture d1 >"$tmp/old.tsv"
fixture d3 >"$tmp/held.tsv"
test_run(){
    mkdir -- "$tmp/$1"
    (cd "$tmp/$1" && "$run" "$tmp/roster.tsv") 2>"$tmp/$1.log"
}
test_run before
# p0 and p5 are aliases. The cut ordinal moves as primitives are appended.
# p2 and p3 had indirect use and cannot be first payments.
awk '$1=="d3"&&$4==0&&$7==8&&$10==1&&$12==0&&$13==1&&$15==1&&$16==1{a=1}
     $1=="d3"&&$4==1&&$7==9&&$10==1&&$12==1&&$13==1{b=1}
     END{exit !(a&&b)}' "$tmp/before/coverage.tsv"
# Drawing 50 of 71 tied coordinates must hit at least one of two marked
# coordinates with the exact without-replacement probability.
awk '$1=="r13_only"&&$3=="column"&&$6==0&&$7=="uniform"{
        err=$17-(1-21*20/(71*70));if(err<1e-8&&err> -1e-8)ok=1
     } END{exit !ok}' "$tmp/before/scores.tsv"
fixture d3 1 >"$tmp/held.tsv"
test_run changed
if cmp -s "$tmp/before/coverage.tsv" "$tmp/changed/coverage.tsv"; then exit 1;fi
# Change both a future support and the corresponding held-out payment.
# All earlier forecasts within this dataset must be unchanged.
cmp <(awk '$4=="d3"' "$tmp/before/scores.hash.tsv") <(awk '$4=="d3"' "$tmp/changed/scores.hash.tsv")
reject(){
    if test_run "$1"; then echo "accepted corrupt input $1" >&2; exit 1;fi
    grep -Fq -- "$2" "$tmp/$1.log"
}
fixture d3 |sed $'/^D\t1\t0\t1\t/s/0$/1/' >"$tmp/held.tsv"
reject residual 'wrong signed residual'
fixture d3 |sed $'/^R\t1\t0\tp8/s/p8/p3/' >"$tmp/held.tsv"
reject alias 'duplicate row'
fixture d3 |sed '$d' >"$tmp/held.tsv"
reject truncated 'truncated history'
fixture d1 >"$tmp/held.tsv"
reject dataset 'identity crosses folds'
echo 'growth forecast fixtures passed'
