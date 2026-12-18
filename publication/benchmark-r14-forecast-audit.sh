#!/usr/bin/env bash
# Extra labels for the frozen R13-only rankings, kept out of the main panel.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r14-forecast-audit: $*" >&2; exit 1; }
(( $# == 3 )) || die 'usage: benchmark-r14-forecast-audit.sh REPORT NEW_DIR reuse|tail|d3-tail|d4-tail'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
report=$(realpath -e -- "$1")
(cd "$report"; sha256sum --quiet -c SHA256SUMS; sha256sum --quiet -c build.sha256)
mkdir -- "$2"; cd -- "$2"
case $3 in
    reuse) parent=base; action=reuse; datasets=(d3 d4);;
    tail) parent=more; action=tail; datasets=(d3 d4);;
    d3-tail|d4-tail) parent=more; action=tail; datasets=("${3%-tail}");;
    *) die 'unknown check';;
esac
sha() { sha256sum <"$1" | cut -d' ' -f1; }
sha256sum -- "$here/benchmark-r14-forecast-audit.sh" "$report"/{SHA256SUMS,roster.tsv} >inputs.sha256
keys='verified history history_frames history_sha256 lower_bound incremental reused'
printf 'dataset\taction\tparent_proof\t%s\n' "${keys// /$'\t'}" >extras.tsv
for d in "${datasets[@]}"; do
    path=$(awk -F '\t' -v name="/$d-$parent/HISTORY.tsv" '$3=="r14" && index($5,name) {print $5}' "$report/roster.tsv")
    [[ -s $path ]] || die "missing $d-$parent"
    dir=${path%"$parent/HISTORY.tsv"}$action
    values=$(awk -v keys="$keys" -f "$here/bench-json.awk" "$dir/RESULT.json")
    read -r verified history frames digest lower incremental reused <<<"$values"
    [[ $verified == true && $history == true && $frames == 3 && $incremental == true ]] || die "unverified $dir"
    [[ $digest == "$(sha "$dir/HISTORY.tsv")" ]] || die "history mismatch $dir"
    cmp "${path%/*}/source.pb" "$dir/source.pb"
    if [[ $action == reuse ]]; then
        proof=$(awk -F '\t' '$1=="P" {print $3; exit}' "$path")
    else
        proof=$(sha "${path%/*}/proof.txt")
    fi
    [[ $proof == "$(awk -F '\t' '$1=="P" {print $3; exit}' "$dir/HISTORY.tsv")" ]] || die "unmatched $dir parent"
    sha256sum -- "$dir"/{HISTORY.tsv,RESULT.json,proof.txt,source.pb} "$path" >>inputs.sha256
    printf '%s\t%s\t%s\t%s\n' "$d" "$action" "$proof" "$values" >>extras.tsv
done
if [[ $action == reuse ]]; then
    src="$here/benchmark-r14-forecast-intersection.cpp"
    sha256sum -- "$src" >>inputs.sha256
    "${CXX:-g++}" -std=c++20 -Wall -Wextra -Wpedantic -O2 "$src" -o intersection
    ./intersection "$report"
else
    # Appending later growth must not change any original held-out ranking.
    # Include the matching main panel only once in the incoming sequence.
    awk -F '\t' 'BEGIN{OFS=FS} NR==FNR{held[$1]=1;next} {print}
        $2 in held && $3=="r14" && sub(/-more\/HISTORY.tsv$/, "-tail/HISTORY.tsv",$5){print}' \
        extras.tsv "$report/roster.tsv" >roster.tsv
    "$report/forecast" roster.tsv
    awk -F '\t' 'NR==FNR{if($1=="r13_only")old[$0]=1;next}
        $1=="r13_only"{delete old[$0]} END{for(i in old)exit 1}' "$report/scores.hash.tsv" scores.hash.tsv ||
        die 'prior held score changed'
    # Record only the new decisions in the supplemental exports.
    awk -F '\t' 'NR==FNR{prior[$1,$3,$4]=1;next}
        FNR==1 || !(($1,$3,$4) in prior)' "$report/coverage.tsv" coverage.tsv >tail-coverage.tsv
    [[ $(wc -l <tail-coverage.tsv) == $((1+2*${#datasets[@]})) ]] || die 'missing growth step'
    awk -F '\t' 'NR==FNR{added[$1,$3,$4]=1;next}
        FNR==1 || ($1=="r13_only" && ($4,$5,$6) in added)' tail-coverage.tsv scores.tsv >tail-scores.tsv
fi
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv inputs.sha256 >SHA256SUMS
