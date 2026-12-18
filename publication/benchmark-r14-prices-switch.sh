#!/usr/bin/env bash
# Apply just the four-cycle payment switch to each recorded v5 receipt and
# replay the result directly. No LP is used to produce these receipts.
set -euo pipefail
export LC_ALL=C
(( $# >= 3 && $# <= 4 )) || { echo "usage: $0 R13_DIR R14_DIR PRICE_DIR [CPU]" >&2; exit 2; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
r=$(realpath -e -- "$2")
p=$(realpath -e -- "$3")
taskset -cp "${4:-6}" $$ >/dev/null
cd -- "$p"
sha256sum --quiet -c analysis-inputs.sha256 exchange.sha256
mkdir -- switched
cd -- switched
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
bin=$s/final/install/bin/larch3
sha256sum "$bin" "$here/benchmark-r14-prices-switch.sh" "$p/exchanges.tsv" > inputs.sha256
for step in 6 7 8; do
    case $step in
        6) src=$s/d3-tail;;
        7) src=$p/d3-7;;
        8) src=$r/growth/d3-base;;
    esac
    sha256sum "$src"/{proof.txt,source.pb} >> inputs.sha256
    awk -v step="$step" '
        NR==FNR {
            if ($1=="d3" && $2==step && $3=="p28784") {
                if ($6!="p28457" || $8!="p130" || $9!="p142" || $7<$4)exit 1
                ++found; amount=$4; den=$5; avail=$7
            }
            next
        }
        FNR==1 {
            if(found!=1)exit 1
            for(i=1;i<=NF;i++)if($i~/^hybrid_rows=/){
                old=substr($i,13)+0
                $i="hybrid_rows=" (old-(avail==amount))
            }
        }
        $1=="topology_certify_hybrid" {
            if($3!="ordinal=" (seen+0) || ($6!="n=0" && $7!="d=" den))exit 1
            if($4=="kind=w" && $5=="index=130")exit 1
            if($4=="kind=w" && $5=="index=142"){
                ++w; $6="n=" (substr($6,3)+amount)
            }
            if($4=="kind=q" && $8=="terms=0:0,0:309,0:457,0:490,8532:1,9438:1"){
                if($6!="n=" avail)exit 1
                first=seen; ++partner
                if(avail==amount){++seen;next}
                $6="n=" (avail-amount)
            }
            if($4=="kind=q" && $8=="terms=0:0,0:272,0:309,0:457,6189:1,7560:1"){
                if(!partner || $6!="n=" amount)exit 1
                ++replaced; NF=7; $4="kind=w"; $5="index=130"
            }
            if($4=="kind=g"){
                n=split(substr($8,7),a,",")
                for(i=1;i<=n;++i)if(a[i]+0>=first)exit 1
            }
            $3="ordinal=" nextid++; ++seen
        }
        {print}
        END{if(w!=1||replaced!=1||partner!=1||seen!=old||nextid!=old-(avail==amount))exit 1}
    ' "$p/exchanges.tsv" "$src/proof.txt" > "$step.txt"
    PATH=/nonexistent "$bin" verify --source "$src/source.pb" --proof "$PWD/$step.txt" \
        --memory-mib 4096 --verify-work 100000000000 --seconds 1200 > "$step.json"
    [[ $(fields "$step.json" 'verified lower_bound upper_bound gap') == \
       "$(fields "$src/RESULT.json" 'verified lower_bound upper_bound gap')" &&
       $(fields "$step.json" verified) == true &&
       $(fields "$step.json" proof_sha256) == "$(sha256sum < "$step.txt" | cut -d' ' -f1)" ]]
    fields "$step.json" 'lower_bound upper_bound gap verify_work'
done
sha256sum --quiet -c inputs.sha256
sha256sum inputs.sha256 {6,7,8}.{txt,json} > SHA256SUMS
