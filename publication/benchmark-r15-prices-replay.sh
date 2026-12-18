#!/usr/bin/env bash
# Publish no changes to source banks. Rewrite only positive hybrid masses
# and the reduced charge in private v5 receipts, then independently replay.
set -euo pipefail
export LC_ALL=C
(( $# >= 4 && $# <= 5 )) || { echo "usage: $0 R14_DIR PRICE_DIR AUDIT_DIR NEW_DIR [CPU]" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
r=$(realpath -e -- "$1")
p=$(realpath -e -- "$2")
a=$(realpath -e -- "$3")
taskset -cp "${5:-6}" $$ >/dev/null
mkdir -- "$4"
cd -- "$4"
b=$r/final/install/bin/larch3
digest() { sha256sum | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
sha256sum "$b" "$here"/benchmark-r15-prices-replay.sh "$a"/{banks,alternate}.tsv > inputs.sha256
printf 'bank\tn\td\tlower\tupper\tgap\tverify_work\tproof_sha256\n' > replay.tsv
for id in old observed no-shape; do
    case $id in
        old) d=$p/parent/run;;
        observed) d=$r/growth/d4-tail;;
        no-shape) d=$p/no-shape/run;;
    esac
    sha256sum "$d"/{proof.txt,source.pb,HISTORY.tsv,RESULT.json} >> inputs.sha256
    read -r n den < <(awk -v id="$id" '$1==id{print $13,$14}' "$a/banks.tsv")
    # These three sources retain the original ordinals of every payee.
    # In no-shape, only later unpaid ordinals shift past the omitted row.
    awk -v id="$id" -v n="$n" -v den="$den" '
    function gcd(a,b,  c){while(b){c=a%b;a=b;b=c}return a}
    function fail(msg){print msg > "/dev/stderr"; invalid=1; exit 1}
    role=="weights" {
        if($1==id){
            if($2 in corrected || $4!=den)fail("bad correction")
            corrected[$2]=$3; ++count
        }
        next
    }
    role=="history" {
        if($1=="M"){
            key[$2,++size[$2]]=$4
            orig[$2,size[$2]]="n=" $5 " d=" $6
            frame=$2
        }
        next
    }
    FNR==1 {
        if($1!="topology_certify" || n<=0 || den<=0 || n>=4503599627370496)fail("unexpected claim")
        q=gcd(n,den)
        for(i=1;i<=NF;i++){
            if($i~/^hybrid_numerator=/){$i=sprintf("hybrid_numerator=%.0f",n/q);++nset}
            if($i~/^hybrid_denominator=/){$i=sprintf("hybrid_denominator=%.0f",den/q);++dset}
        }
    }
    $1=="topology_certify_hybrid" && $6!="n=0" {
        row=key[frame,++paid]
        if(orig[frame,paid]!=$6 " " $7 || !(row in corrected))fail("unmatched payee " row)
        $6="n=" corrected[row]; $7="d=" den
        delete corrected[row]
    }
    {print}
    END{if(invalid||paid!=count||paid!=size[frame]||nset!=1||dset!=1)exit 1}
    ' role=weights "$a/alternate.tsv" role=history "$d/HISTORY.tsv" role=proof "$d/proof.txt" > "$id.txt"
    PATH=/nonexistent "$b" verify --source "$d/source.pb" --proof "$PWD/$id.txt" \
      --memory-mib 4096 --verify-work 100000000000 --seconds 1200 > "$id.json"
    [[ $(fields "$id.json" verified) == true &&
       $(fields "$id.json" 'lower_bound upper_bound gap') == "$(fields "$d/RESULT.json" 'lower_bound upper_bound gap')" &&
       $(fields "$id.json" proof_sha256) == "$(digest < "$id.txt")" &&
       $(fields "$id.json" source_sha256) == "$(digest < "$d/source.pb")" ]]
    printf '%s\t%s\t%s\t%s\n' "$id" "$n" "$den" "$(fields "$id.json" 'lower_bound upper_bound gap verify_work proof_sha256')" >> replay.tsv
done
sha256sum --quiet -c inputs.sha256
sha256sum inputs.sha256 replay.tsv {old,observed,no-shape}.{txt,json} > SHA256SUMS
cat replay.tsv
