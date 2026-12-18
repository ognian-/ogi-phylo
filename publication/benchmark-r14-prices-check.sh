#!/usr/bin/env bash
# Check the omission against the complete bank and replay only proof bytes.
set -euo pipefail
export LC_ALL=C
(( $# >= 2 && $# <= 3 )) || { echo "usage: $0 R13_DIR PRICE_DIR [CPU]" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
out=$(realpath -e -- "$2")
bin=$s/final/install/bin/larch3
taskset -cp "${3:-6}" $$ >/dev/null
cd -- "$out/omission"
sha256sum --quiet -c inputs.sha256 SHA256SUMS
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
digest() { sha256sum | cut -d' ' -f1; }
[[ $(fields log.json history_sha256) == "$(digest < run/HISTORY.tsv)" ]]
# Restrict comparison to the full input catalogue. The old cuts use only
# pre-existing primitives and cannot depend on the held-out shape.
awk -F '\t' '
function fail(msg){print msg > "/dev/stderr"; invalid=1;exit 1}
$1=="H" || $1=="B" || $1=="W" {
    if(FNR==NR)header[++n]=$0
    else if(header[++m]!=$0)fail("partition changed")
}
$1=="R" {
    k=$4
    if(NR==FNR){
        if(k=="p28784"){held++;next}
        if(substr(k,1,1)=="p"&&substr(k,2)+0>28784) k="p" (substr(k,2)-1)
        if(k in source)fail("duplicate input")
        source[k]=substr($0,index($0,$4)+length($4)); ++before
    }else{
        if(!(k in source) || source[k]!=substr($0,index($0,$4)+length($4)))fail("changed retained row " k)
        delete source[k]; ++after
    }
}
END {if(invalid||before!=30667||before!=after||held!=1||n!=m)exit 1}
' "$s/d3-tail/HISTORY.tsv" run/HISTORY.tsv
PATH=/nonexistent "$bin" verify --source "$PWD/run/source.pb" --proof "$PWD/run/proof.txt" \
    --memory-mib 4096 --verify-work 100000000000 --seconds 1200 > replay.json
[[ $(fields replay.json 'verified lower_bound upper_bound gap') == "$(fields log.json 'verified lower_bound upper_bound gap')" &&
   $(fields replay.json verified) == true && $(fields replay.json upper_bound) == 9364 &&
   $(fields replay.json proof_sha256) == "$(digest < run/proof.txt)" &&
   $(fields replay.json source_sha256) == "$(digest < "$s/d3-tail/source.pb")" &&
   $(fields replay.json 'observations_sha256 reference_sha256') == \
       "$(awk -F '\t' '$1=="H" {print $4 "\t" $5}' "$s/d3-tail/HISTORY.tsv")" ]]
# Compare supports using the original ordinals. The cycle replacement is
# deterministic even if the native solver finds a different optimal face.
awk -F '\t' 'BEGIN{OFS="\t"}
    $1=="M" && NR==FNR && $2==2 {expected[$4]=$5; if($6!=1056)exit 1}
    $1=="M" && NR!=FNR && $2==0 {
        k=$4; if(substr(k,1,1)=="p" && substr(k,2)+0>=28784)k="p" (substr(k,2)+1)
        actual[k]=$5; den[k]=$6
    }
    END{
        if(expected["p28784"]!=528 || expected["p28457"]!=528)exit 1
        delete expected["p28784"];delete expected["p28457"]
        expected["p130"]+=528;expected["p142"]+=528
        for(k in expected){
            ++n
            if(k in actual){++both;if(expected[k]*den[k]==actual[k]*1056)++same}
        }
        for(k in actual)++m
        print "cycle_rows","native_rows","common","same_mass"
        print n,m,both+0,same+0
    }' "$s/d3-tail/HISTORY.tsv" run/HISTORY.tsv > switch.tsv
sha256sum replay.json switch.tsv "$here"/benchmark-r14-prices-{check,omit}.sh > check.sha256
cat switch.tsv replay.json
