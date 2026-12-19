#!/usr/bin/env bash
# Independent comparison of named child partitions, after all searches.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo "usage: $0 RESULTS POSTPAIR_DIRECTORY" >&2; exit 1; }
taskset -pc 2 "$BASHPID" >/dev/null
A=$(realpath -e -- "$1")
O=$(realpath -e -- "$2")
P=$A/larch3-r17.beSc2vA4/founder/tools/incidence/private
[[ $(sha256sum < "$P" | cut -d' ' -f1) == 8b0a13425cd49ca0ba2b5bddfd93163598bdb6a5f3233eb28a3d27287bd87803 ]]
(cd "$O" && sha256sum --quiet -c SHA256SUMS)
for trial in direct-c direct-r exchange-cr exchange-rc; do
    (cd "$O/$trial" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
done
parents=("$O"/direct-{c,r}/run/source.pb)
children=("$O"/exchange-{cr,rc}/run/exchange.pb)
mkdir "$O/partitions"
cp -p "$0" "$O/partitions/"
cd "$O/partitions"
sha256sum "$P" "${parents[@]}" "${children[@]}" "$O/report/R19-postpair-checked.tsv" > inputs.sha256
printf 'panel\tview\tmember\ttotal\tdifferent_shared_covers\tprivate_rules\talso_in_first\talso_in_second\twork\n' > R19-postpair-partitions.tsv
for pair in parents children; do
    if [[ $pair == parents ]]; then files=("${parents[@]}" "${children[@]}")
    else files=("${children[@]}" "${parents[@]}"); fi
    printf '%q ' taskset -c 2 env -i PATH=/nonexistent LC_ALL=C "$P" 2 "${files[@]}" > "$pair.cmd"
    echo >> "$pair.cmd"
    TIMEFORMAT='%3R %3U %3S'
    { time env -i PATH=/nonexistent LC_ALL=C "$P" 2 "${files[@]}" > "$pair.tsv" 2> "$pair.log"; } 2> "$pair.time"
    for i in "${!files[@]}"; do
        h=$(sha256sum < "${files[i]}" | cut -d' ' -f1)
        expected=$(awk -F '\t' -v hash="$h" '$4==hash{print $5,$6; exit}' "$O/report/R19-postpair-checked.tsv")
        [[ -n $expected && $expected == "$(awk -v i="$i" '$1==i+1{print $2,$3}' "$pair.log")" ]]
    done
    awk -v panel="$pair" -F '\t' '
        NR==FNR {
            if ($1 ~ /^work=/) { work=substr($1,6); next }
            if ($1!=NR) exit 1
            score[$1]=$2
            next
        }
        FNR>1 {
            if (length($8)!=4 || substr($8,$2,1)!=1) exit 1
            key=$1 SUBSEP $2
            privateRules[key]++
            shared[key]+=$7
            first[key]+=substr($8,3,1)
            second[key]+=substr($8,4,1)
        }
        END {
            if (!work) exit 1
            for (i=1;i<=2;++i) {
                view=(i==1?"raw":"contracted")
                if (shared[view,1]!=shared[view,2]) exit 1
                for (j=1;j<=2;++j) {
                    key=view SUBSEP j
                    print panel,view,j,score[j],0+shared[key],0+privateRules[key],0+first[key],0+second[key],work
                }
            }
        }
    ' OFS='\t' "$pair.log" "$pair.tsv" >> R19-postpair-partitions.tsv
done
sha256sum --quiet -c inputs.sha256
sha256sum inputs.sha256 *.sh *.cmd *.tsv *.log *.time > SHA256SUMS
cat R19-postpair-partitions.tsv
