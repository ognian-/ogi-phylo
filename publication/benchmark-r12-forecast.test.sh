#!/usr/bin/env bash
# Synthetic anti-leakage and ordinal remapping checks, no archived data.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
mkdir banks
"${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra "$here/benchmark-r12-forecast.cpp" -o analyze
# 72 primitives plus a cut. Both children insert one primitive before that cut.
# The sole checked hint is feasible on the original bank and fails the extension.
bank() {
    awk -v later="$1" -v pay="$2" -v stale="$3" '
    BEGIN {
        print "BANK",72,72,73+later,72+later,1+2*later,0,later,0,1,72
        for(i=0;i<72;++i)print 4,1,1,1,2,i,1,(i+1)%72,1
        if(later)print 4,1,4,1,3,0,1,1,1,2,1
        print 100,1,1,2,2,3,1,5,1
        if(later)print pay,1,7
        else print 0,1,7
        if(later){print 72,1,8;print 73,1,9}
        for(i=0;i<72;++i)printf "%d ",!stale
        print "\nEND"
    }'
}
for x in 1 3; do
    bank 0 0 0 > "banks/a$x"
    bank 1 "$x" 0 > "banks/b$x"
done
printf 'name\tcase\tparent\tchild\twork\tverify_work\n' > panel.tsv
printf 'first\td1\ta1\tb1\t1\t1\nsecond\td3\ta3\tb3\t1\t1\n' >> panel.tsv
./analyze >/dev/null
awk 'NR>1 && ($11!=72 || $12!=2 || $14!=1 || $15!=1 || $16!=3 || $17!=1 || $18!=3){exit 1}
     END{if(NR!=3)exit 1}' coverage.tsv
# Uniform shortlist expectation for a new three-site support.
awk '$3=="exclude"{p=1-(40*39*38)/(72*71*70);if(($17-p)^2>1e-10)exit 1;++n}
     END{if(!n)exit 1}' predictions.tsv
awk '$3=="exclude"{if($4=="occurrences" || $9!=$11+1-$12)exit 1;++n}
     END{if(n!=44)exit 1}' pools.tsv
awk '$2=="d1"' leaders.tsv | cut -f1-7 > original
cp weights.tsv weights.before
cp summary.tsv summary.before
bank 1 43 0 > banks/new3
printf 'future_later\td3\ta3\tnew3\t1\t1\n' >> panel.tsv
./analyze >/dev/null
cmp weights.before weights.tsv
cmp summary.before summary.tsv
grep -q '^future_later' predictions.tsv
bank 1 22 0 > banks/b1
./analyze >/dev/null
awk '$2=="d1"' leaders.tsv | cut -f1-7 | cmp - original
# Alter one earlier coefficient in a child, then one parent survivor.
sed -i '2s/^4 1 1/4 1 2/' banks/b1
if ./analyze >out 2>log; then exit 1; fi
grep -q 'changed prefix' log
bank 1 22 0 > banks/b1
bank 0 0 1 > banks/a1
if ./analyze >out 2>log; then exit 1; fi
grep -q 'stale whole-bank hint' log
echo 'r12 forecast checks passed'
