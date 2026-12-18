#!/usr/bin/env bash
# Separate F4 event, using the same primal and finite-cover checks. No fit.
set -euo pipefail
export LC_ALL=C
(( $# >= 3 && $# <= 4 )) || { echo "usage: $0 R14_DIR R15_DIR PRICE_DIR [CPU]" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
r=$(realpath -e -- "$1")
e=$(realpath -e -- "$2")
p=$(realpath -e -- "$3")
taskset -cp "${4:-12}" $$ >/dev/null
d=$e/growth/d4-more
bin=$r/final/install/bin/larch3
digest() { sha256sum | cut -d' ' -f1; }
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
[[ $(digest < "$d/HISTORY.tsv") == fa73723e3950b27d3f21c247f8cf439561bb4adb7eb0ecb0db0adf34418fb7b6 &&
   $(digest < "$d/proof.txt") == 114e945450e7a824034ad98a65ba192e1cb00f1b33aa73e15fa408925cd312a7 &&
   $(digest < "$bin") == 83aa6e2b8cc783dae523fa35d310b164c67d4f797a17fd3ff741edda74bfb333 &&
   $(fields "$d/RESULT.json" verified) == true &&
   $(fields "$d/RESULT.json" history_sha256) == "$(digest < "$d/HISTORY.tsv")" ]]
cd "$p"
if [[ ! -e late ]]; then
    mkdir late
    if [[ ! -x analysis/audit ]]; then
        mkdir -p analysis
        "${CXX:-g++}" -std=c++20 -Wall -Wextra -O1 "$here/benchmark-r15-prices-audit.cpp" -o analysis/audit
    fi
    (cd late && ../analysis/audit "$d/HISTORY.tsv" 4 -)
fi
cd late
sha256sum "$bin" "$here"/benchmark-r15-prices-{audit.cpp,late.sh} "$d"/{proof.txt,HISTORY.tsv,source.pb,RESULT.json} \
    banks.tsv alternate.tsv support.tsv covers.tsv bounds.tsv > inputs.sha256
mkdir verifier
# The last step has no appended cuts. Its new incidence rows debit only
# positive occurrence coefficients. Thus setting any of their masses to
# zero preserves feasibility and removes exactly rhs * mass from the score.
awk -F '\t' 'BEGIN{OFS="\t"}
    role=="support" && $1=="observed"{if($3!="incidence"||$4<=0)exit 1; deficit[$2]=$4/$5}
    role=="weights" && $1=="observed"{if($4!=109212)exit 1; n[$2]=$3}
    role=="track" && $1=="F" && $2<4 {if($8!=788232542||$9!=71358)exit 1}
    role=="track" && $1=="R" && $2>0 {
        if($5!=3 && $5!=4)exit 1
        born[$4]=$2; rhs[$4]=$7
        if($2==4 && $4 in n){
            if($5!=3||$8!=1||$9~/:-/||!($4 in deficit))exit 1
            print $4,n[$4],rhs[$4],n[$4]*rhs[$4],sprintf("%.10f",n[$4]*deficit[$4]/109212)
            ++paid
        }
    }
    role=="track" && $1=="M" && $4 in born && ($2!=4 || born[$4]!=4){exit 1}
    END{if(paid!=21)exit 1}' role=support support.tsv role=weights alternate.tsv role=track "$d/HISTORY.tsv" \
    | sort -t $'\t' -k4,4n > verifier/ordered
{ printf 'row\tn_109212\trhs\tloss_n\tpressure\n'; cat verifier/ordered; } > ranked.tsv
printf 'count\tn\td\tlower\tupper\tgap\tverify_work\tproof_sha256\n' > replay.tsv
for count in 19 21; do
    awk -v count="$count" '
        function gcd(a,b, c){while(b){c=a%b;a=b;b=c}return a}
        function fail(){invalid=1;exit 1}
        role=="order"{
            if(FNR<=21-count){omit[$1]=1;loss+=$4}
            if(FNR==22-count)nextloss=loss+$4
            next
        }
        role=="weights"{if($1=="observed"){n[$2]=$3;den=$4}next}
        role=="track"{
            if($1=="M"&&$2==4){key[++size]=$4;old[size]="n=" $5 " d=" $6}
            next
        }
        FNR==1{
            score=1206600435-loss
            if(score<=11048*den || (count==19 && 1206600435-nextloss>11048*den))fail()
            g=gcd(score,den)
            for(i=1;i<=NF;i++){
                if($i~/^hybrid_rows=/)$i="hybrid_rows=" (substr($i,13)-(21-count))
                if($i~/^hybrid_numerator=/)$i=sprintf("hybrid_numerator=%.0f",score/g)
                if($i~/^hybrid_denominator=/)$i=sprintf("hybrid_denominator=%.0f",den/g)
            }
            printf "%.0f\t%.0f\n",score,den > "verifier/" count ".charge"
        }
        $1=="topology_certify_hybrid"{
            if($3!="ordinal=" (seen+0))fail()
            if($6!="n=0"){
                k=key[++paid]
                if(!(k in n)||old[paid]!=$6 " " $7)fail()
                if(k in omit){if(!removed)first=seen; ++removed; ++seen; next}
                $6="n=" n[k]; $7="d=" den
            }
            if($4=="kind=g" && removed){
                terms=split(substr($8,7),a,",")
                for(i=1;i<=terms;i++)if(a[i]+0>=first)fail()
            }
            $3="ordinal=" nextid++; ++seen
        }
        {print}
        END{if(invalid||paid!=size||removed+0!=21-count||nextid!=seen-removed)exit 1}
    ' role=order verifier/ordered role=weights alternate.tsv role=track "$d/HISTORY.tsv" \
      role=proof "$d/proof.txt" > "verifier/$count.txt"
    PATH=/nonexistent "$bin" verify --source "$d/source.pb" --proof "$PWD/verifier/$count.txt" \
        --memory-mib 4096 --verify-work 100000000000 --seconds 1200 > "verifier/$count.json"
    [[ $(fields "verifier/$count.json" verified) == true &&
       $(fields "verifier/$count.json" lower_bound) == 11049 &&
       $(fields "verifier/$count.json" proof_sha256) == "$(digest < "verifier/$count.txt")" &&
       $(fields "verifier/$count.json" source_sha256) == "$(digest < "$d/source.pb")" ]]
    printf '%s\t%s\t%s\n' "$count" "$(cat "verifier/$count.charge")" \
      "$(fields "verifier/$count.json" 'lower_bound upper_bound gap verify_work proof_sha256')" >> replay.tsv
done
sha256sum --quiet -c inputs.sha256
sha256sum inputs.sha256 *.tsv verifier/* > SHA256SUMS
cat replay.tsv
