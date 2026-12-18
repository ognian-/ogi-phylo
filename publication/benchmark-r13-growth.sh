#!/usr/bin/env bash
# Report the last two d3 rounds and the four d4 solo rounds, including
# intermediate numerical decisions. Only final receipts receive proof credit.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-growth: $*" >&2; exit 1; }
(( $# == 4 )) || die 'usage: benchmark-r13-growth.sh VERIFIER D3_TAIL D4_LONG NEW_DIR'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
bin=$(realpath -e -- "$1")
mkdir -- "$4"
out=$(realpath -e -- "$4")
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
sha256sum -- "$bin" "$here/benchmark-r13-growth.sh" "$here/bench-json.awk" > "$out/inputs.sha256"
printf 'case\tstep\tfit_work\tpivots\tconverged\tlimited\tnumerator\tdenominator\tpacking_floor\tadded\tpaid\tnew_paid\tawakened\treturned\tfinal_lb\ttotal_work\tverify_work\n' > "$out/results.tsv"
run() {
    local id=$1 src=$2 offset=$3 frames=$4 report=$2/RESULT.json check=$out/$1 args name
    mkdir "$check"
    sha256sum -- "$report" "$src"/{source.pb,proof.txt,HISTORY.tsv} >> "$out/inputs.sha256"
    cp -- "$src"/{source.pb,proof.txt} "$check/"
    for name in witness.pb plan.txt; do
        if [[ -f $src/$name ]]; then cp -- "$src/$name" "$check/"; fi
    done
    [[ $(fields "$report" history_sha256) == $(sha256sum < "$src/HISTORY.tsv" | cut -d' ' -f1) ]] || die 'changed history'
    PATH=/nonexistent "$bin" verify --certificate "$check" --seconds 1200 --verify-work 120000000000 --memory-mib 4096 > "$check/replay.json"
    [[ $(fields "$check/replay.json" 'verified lower_bound upper_bound') == "$(fields "$report" 'verified lower_bound upper_bound')" &&
       $(fields "$report" 'verified history_frames') == true$'\t'"$frames" ]] || die "verification mismatch $id"
    args=$(fields "$report" 'lower_bound work verify_work')
    awk -v id="$id" -v offset="$offset" -v frames="$frames" -v totals="$args" -F '\t' '
        BEGIN {OFS="\t"}
        $1=="H" && ($2!=1 || $3!="full") {exit 1}
        $1=="R" {
            if ($4 in born || $3!=0) exit 1
            born[$4]=$2
            if ($2>0) added[$2]++
        }
        $1=="F" {
            if ($2!=n || $11!=1 || $9<=0) exit 1
            result[n++]=$5 OFS $4 OFS $6 OFS $7 OFS $8 OFS $9 OFS $10
        }
        $1=="M" && $2>=0 {
            f=$2+0; k=$4
            if (!(k in born) || $3!=0 || $5<=0 || $6<=0 || f!=n-1 || (k in last && last[k]>=f)) exit 1
            paid[f]++
            if (f>0) {
                if (born[k]==f) first[f]++
                else if (!(k in last) || last[k]<f-1) {
                    awakened[f]++
                    if (k in last) returned[f]++
                }
            }
            last[k]=f
        }
        $1=="E" {ok=($2==n && n==frames)}
        END {
            if (!ok) exit 1
            for (f=0;f<n;f++) print id,offset+f,result[f],added[f]+0,paid[f]+0,first[f]+0,awakened[f]+0,returned[f]+0,(f==n-1?totals:"-\t-\t-")
        }' "$src/HISTORY.tsv" | tee -a "$out/results.tsv"
}
run d3 "$(realpath -e -- "$2")" 4 3
run d4 "$(realpath -e -- "$3")" 0 5
sha256sum --quiet -c "$out/inputs.sha256"
(cd "$out" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
