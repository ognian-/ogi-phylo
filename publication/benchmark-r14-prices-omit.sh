#!/usr/bin/env bash
# Remove only the slack pair p28784 from the frozen d3 step-6 catalogue.
# Start from the step-5 proof. The BANK1 reader reconstructs every retained
# coefficient from the recipes and compares the entire encoding bytewise.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-prices-omit: $*" >&2; exit 1; }
(( $# >= 3 && $# <= 4 )) || die 'usage: benchmark-r14-prices-omit.sh R13_DIR PRICE_DIR NEW_DIR [CPU]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
p=$(realpath -e -- "$2")
bin=$s/final/install/bin/larch3
cpu=${4:-6}
taskset -cp "$cpu" $$ >/dev/null
mkdir -- "$3"
cd -- "$3"
hist=$s/d3-tail/HISTORY.tsv
src=$p/d3-5
digest() { sha256sum | cut -d' ' -f1; }
[[ $(digest < "$bin") == 0ea3f55794898d13d1b5f90c885b08b0c34ede651f03194421fcf5dcdd03f6ef &&
   $(digest < "$hist") == 4a7585c45987b7da85306e7ab7511dba6f1f816584fa0a52ff9fa7a7dbf5c634 &&
   $(digest < "$src/proof.txt") == 4d9bbbfd048cf13b3af4fdacd43260601bdba366adfef29a1b51f8ed89260655 ]] ||
   die 'unrecognized step or binary'
sha256sum "$bin" "$hist" "$src"/{proof.txt,source.pb} > inputs.sha256
awk -F '\t' '
function to_pairs(s,mode,   n,r,i,x,kv) {
    if(s=="-")return "0"
    n=split(s,x,","); r=n
    for(i=1;i<=n;++i){
        if(split(x[i],kv,":")!=2)exit 1
        if(mode=="K"){
            if(kv[1]!~/^p[0-9]+$/ || substr(kv[1],2)+0>=28784)exit 1
            kv[1]=substr(kv[1],2)
        }
        r=r " " kv[1] " " kv[2]
    }
    return r
}
$1=="H"{sites=$6;base=$8}
$1=="P"{cols=$4}
$1=="R"{
    i=substr($4,2)+0
    if($4=="p28784"){
        if($5!=4 || $9!="6188:1,7559:1" || $2!=2)exit 1
        omit++
        next
    }
    if(i>28784 && $5!=3 && $5!=4)exit 1
    row[$4]="R " $7 " " $8 " " to_pairs($9,"R")
    if($5==14){
        ids[++cuts]=$4
        recipe[$4]="K " $6 " " to_pairs($10,"K")
    }else{
        chosen[++np]=$4
        recipe[$4]="P " $5 " " $6 " " to_pairs($11,"P")
    }
}
END{
    if(omit!=1||np+cuts!=30667)exit 1
    print "BANK1",sites,cols,base,np,cuts
    for(i=1;i<=np;++i)print row[chosen[i]]
    for(i=1;i<=cuts;++i)print row[ids[i]]
    for(i=1;i<=np;++i)print recipe[chosen[i]]
    for(i=1;i<=cuts;++i)print recipe[ids[i]]
}' "$hist" > omitted.bank
cmd=(taskset -c "$cpu" env PATH=/nonexistent "$bin" refit --fast --history --resume "$src"
    --bank "$PWD/omitted.bank" --work 400000000000 --verify-work 100000000000 --seconds 3600
    --memory-mib 4096 --out "$PWD/run")
{ printf '%q ' "${cmd[@]}"; echo; } > command
"${cmd[@]}" > log.json 2> error
cmp log.json run/RESULT.json
sha256sum --quiet -c inputs.sha256
awk -v keys="verified lower_bound packing_lower numerator denominator final_rows work verify_work" -f "$here/bench-json.awk" log.json
find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
