#!/usr/bin/env bash
# Synthetic reader/math tests, never a proof. Optional argument uses a
# precompiled forecast executable to keep tests cheap during development.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if (( $# == 1 )); then run=$(realpath -e -- "$1")
else
    run=$tmp/forecast
    "${CXX:-g++}" -std=c++20 -Wall -Wextra -Wpedantic -O1 "$here/benchmark-r13-forecast.cpp" -o "$run"
fi
fixture() {
    local d=$1 arm=$2
    mkdir -p "$tmp/data/$d/$arm"
    awk -v d="$d" -v arm="$arm" '
    function pay(k,row,   j) {
        print "M",0,k,row,1,1
        if(row=="g0") used[1]=used[2]=1
        else if(row=="g1") used[3]=used[4]=1
        else if(row=="p6") used[5]=1
        else if(row!="p7") used[substr(row,2)+0]=1
    }
    BEGIN {
        OFS="\t"
        parts=length(arm)
        print "H",1,(parts==1?"full":"joint"),d,"ref",6,30,4,parts
        for(k=0;k<parts;k++){
            print "P",k,substr(arm,k+1,1),7,8,2
            print "B",k,0,6,1,"5,6"
            for(j=0;j<6;j++)print "R",-1,k,"p"j,4,j,1,1,j":1","-","-"
            print "R",-1,k,"p6",2,0,0,1,"5:1,6:-1","-","-"
            print "R",-1,k,"p7",3,1,1,1,"6:1","-","-"
            print "R",-1,k,"g0",14,2,1,1,"1:1,2:1","p1:1,p2:1","-"
            print "R",-1,k,"g1",14,2,1,1,"3:1,4:1","p3:1,p4:1","-"
            print "M",-1,k,"p0",1,1
        }
        print "F",0,6,3,2,1,0,7,1,7,parts
        if (arm=="a"){pay(0,"p0");pay(0,"p4");pay(0,"p6");pay(0,"p7")}
        if (arm=="b")pay(0,"p1")
        if (arm=="c")pay(0,"p2")
        if (arm=="ab"){pay(0,"p1");pay(0,"g1");pay(0,"p6");pay(0,"p7");pay(1,"p2")}
        if (arm=="ac"){pay(0,"p0");pay(0,"g0");pay(1,"p3");pay(1,"p4")}
        for(k=0;k<parts;k++)for(j=(k?6:0);j<=6;j++)
            print "D",0,k,j,(j==6||j==length(d)||arm=="b"? "4607182418800017408":"0"),(j==6?0:1-used[j])
        print "E",1
    }' >"$tmp/data/$d/$arm/HISTORY.tsv"
}
for d in d1 d3 d4;do for arm in a b c ab ac;do fixture "$d" "$arm";done;done
test_run() {
    mkdir -- "$tmp/$1"
    (cd "$tmp/$1" && "$run" - "$tmp/data") 2>"$tmp/$1.log"
}
test_run before
awk '$1=="swap" && $2=="payment" && $3=="d1" && $10==2 && $11==1 {ok=1} END{exit !ok}' "$tmp/before/coverage.tsv"
awk '$1=="joint" && $2=="ingredient" && $3=="d1" && $4=="ab0" && $8==2 {ok=1} END{exit !ok}' "$tmp/before/coverage.tsv"
awk '$1=="d1" && $2=="payment" && $3=="local" && $9==$5+$6 && $10==0.5 {ok=1} END{exit !ok}' "$tmp/before/switches.tsv"
# Exchange payments across sides in the held AC outcome. Its labels
# change, every forecast within that entire dataset must stay fixed.
path=$tmp/data/d1/ac/HISTORY.tsv
sed -i -e $'s/^M\t0\t0\tp0\t/M\t0\t0\tp4\t/' -e $'s/^M\t0\t1\tp4\t/M\t0\t1\tp0\t/' "$path"
test_run changed
if cmp -s "$tmp/before/coverage.tsv" "$tmp/changed/coverage.tsv"; then
    echo "fixture did not change future labels" >&2
    exit 1
fi
cmp <(awk '$3=="d1"' "$tmp/before/forecasts.tsv") <(awk '$3=="d1"' "$tmp/changed/forecasts.tsv")
# Sibling and swap labels depend on the input identity and the sign of
# each load. Reject drift and broken frames explicitly.
reject() {
    if test_run "$1"; then echo "accepted corrupt input $1" >&2; exit 1;fi
    grep -Fq -- "$2" "$tmp/$1.log"
}
sed -i $'s/^P\t1\tc\t/P\t1\tbad\t/' "$path"
reject receipt 'changed partner input'
fixture d1 ac
sed -i $'/^D\t0\t0\t1\t/s/0$/1/' "$path"
reject slack 'mismatched residual'
fixture d1 ac
sed -i $'/^D\t0\t1/d' "$path"
reject price 'missing price'
fixture d1 ac
sed -i '$d' "$path"
reject truncated 'unterminated history'
fixture d1 ac
sed -i $'s/^H\t1\tjoint\td1\t/H\t1\tjoint\td3\t/' "$path"
reject lineage 'dataset assigned to inconsistent fold'
echo "partner forecast fixtures passed"
