#!/usr/bin/env bash
# Combine only named completed pairs. Never sweep in pilots or incomplete runs.
set -euo pipefail
export LC_ALL=C
(( $# >= 2 )) || { echo 'usage: benchmark-r13-branch-collect.sh ROOT PAIR [PAIR ...]' >&2; exit 2; }
cd "$1"
shift
first=1
pins=()
for pair in "$@"; do
    [[ $pair =~ ^[A-Za-z0-9_-]+$ ]] || exit 2
    (
        cd "$pair"
        sha256sum --quiet -c pair.sha256 trial.sha256 inputs.sha256
        for arm in ordinary strong; do
            (cd "$arm" && sha256sum --quiet -c files.sha256)
        done
    )
    pins+=("$pair/pair.sha256")
    if ((first)); then
        printf 'case\treceipt_leaves\t' >results.tmp
        head -n1 "$pair/summary.tsv" >>results.tmp
        first=0
    fi
    # A previous split receipt can be returned unchanged. Count its
    # leaves only when the current invocation produced the new proof.
    for arm in ordinary strong; do
        leaves=$(awk '$1=="topology_certify_hybrid" && $4=="kind=leaf"{n++} END{print 0+n}' \
            "$pair/$arm/replay/proof.txt")
        awk -F'\t' -v pair="$pair" -v arm="$arm" -v n="$leaves" '
        NR==1{for(i=1;i<=NF;i++)k[$i]=i; next}
        $1==arm {
            if (++seen!=1 || $k["verified"]!="true") exit 1
            if ($k["branch_proved"]!="true") n=0
            else if (!n || n>$k["branch_leaves"]) exit 1
            print pair "\t" n "\t" $0
        }
        END{if(seen!=1)exit 1}' "$pair/summary.tsv" >>results.tmp
    done
done
awk -F'\t' '
BEGIN{cols="case arm bank target lower_bound upper_bound rows initial_rows startup_work branch_work branch_pivots receipt_leaves branch_proved excluded shared_sample survivors trials trial_closed retained_closed changed_splits work verify_work replay_work excluded_per_billion_branch excluded_per_billion_total full_sha256 initial_sha256 proof_sha256"
n=split(cols,want," ")}
NR==1{for(i=1;i<=NF;i++)k[$i]=i; width=NF}
{if(NF!=width || ++seen[$1,$3]!=1)exit 1
 for(i=1;i<=n;i++){if(!(want[i] in k))exit 1; printf "%s%s",$k[want[i]],i==n?"\n":"\t"}}
' results.tmp >selected.tmp
mv results.tmp results.tsv
mv selected.tmp selected.tsv
sha256sum -- results.tsv selected.tsv "${pins[@]}" >catalog.sha256
sha256sum --quiet -c catalog.sha256
