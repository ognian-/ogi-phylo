#!/usr/bin/env bash
# Synthesize an *offer list* from two menus. The union fit must create
# a real independent history. No dual or charge is manufactured here.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: union R15 NEW_DIR' >&2; exit 1; }
e=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
mkdir -- "$2"
cd -- "$2"
a=$e/contact/mixed/run
b=$e/contact/complements/run
sha256sum -- "$a"/{HISTORY.tsv,RESULT.json,source.pb,proof.txt,discovery.bin} \
    "$b"/{HISTORY.tsv,RESULT.json,source.pb,proof.txt} "$here"/benchmark-r16-forecast-union.sh > inputs.sha256
for d in "$a" "$b";do
    [[ $(awk -v keys='verified history_sha256' -f "$here/bench-json.awk" "$d/RESULT.json") == \
       "$(printf 'true\t%s' "$(sha256sum <"$d/HISTORY.tsv" |cut -d' ' -f1)")" ]]
done
cmp "$a/source.pb" "$b/source.pb"
prefix(){ awk -F'\t' '$1=="F"&&$2==1{exit} {print}' "$1/HISTORY.tsv"; }
cmp <(prefix "$a") <(prefix "$b")
cp "$a/HISTORY.tsv" OLD.tsv
awk -F'\t' '
    BEGIN {OFS="\t"}
    $1=="R" {
        if(NF!=11||$3!=0)exit 1
        key=$7 SUBSEP $8 SUBSEP $9
        if(NR==FNR) {
            known[key]=1
            if($4~/^p/&&"p" np++!=$4)exit 1
        } else if($2==1 && !(key in known)) {
            if($4!~/^p/||($5!=3&&$5!=4)||$8!=1||$10!="-")exit 1
            known[key]=1
            print "p" np,$4 >"original.tsv"
            $2=2
            $4="p" np++
            print
        }
    }' OLD.tsv "$b/HISTORY.tsv" > BATCH.tsv
cut -f4 BATCH.tsv > all.txt
[[ $(wc -l < all.txt) -gt 64 ]]
# This is a catalogue stream accepted by the R15 row exporter only.
# No history reader accepts the appended rows as fitted observations.
sed '$d' OLD.tsv > offers.tsv
printf 'F\t2\t0\t0\t0\t1\t0\t0\t0\t0\t1\n' >>offers.tsv
cat BATCH.tsv >>offers.tsv
printf 'E\t3\n' >>offers.tsv
sha256sum --quiet -c inputs.sha256
sha256sum -- inputs.sha256 *tsv all.txt > catalog.sha256
