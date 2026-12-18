#!/usr/bin/env bash
# Collate fresh and historical pairs separately. Same 6B prechosen checkpoint
# on the cumulative repair meter, excluding intake and the final census.
set -euo pipefail
export LC_ALL=C
(( $# == 1 )) || { echo 'usage: benchmark-r16-startmat-report.sh OUT_ROOT' >&2; exit 1; }
H=$(realpath -e -- "$1")
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
tab case slot mode input ua indexed pairs current wide at_6B first_gain_work third_work search_work audit_work intake_work wall_s cpu_s replayed witness_sha256
for g in late portfolio frontier donors; do
    labels=(- 1 2)
    if [[ $g == late ]]; then labels=(- ascending wide); fi
    declare -a tops
    for i in 1 2; do
        digest=$(awk -v g="$g" -v i="$i" '$1==g && $2==i{print $3}' "$here/benchmark-r16-startmat-inputs.tsv")
        for mode in literal normalized; do
            d=$H/$g-${labels[i]}-$mode
            for folder in "$d" "$d-replay"; do
                (cd "$folder" && sha256sum --quiet -c SHA256SUMS && sha256sum --quiet -c inputs.sha256)
            done
            read -r run arm start total ua gain gap stop wall cpu work audit intake winner < <(tail -1 "$d-replay/summary.tsv")
            [[ $arm == single && $run == "${d##*/}" && $(head -1 "$d/inputs.sha256" | cut -d' ' -f1) == 14a4e98171742637db43e7c7d7cef3e0243767f513e2c93cc8a85779a2b5676e ]]
            [[ $(cut -f1,3-6 "$d/caps.tsv") == "$(tab single 3600 12000000000 1 0)" ]]
            files=$d-replay/checked.tsv
            awk -F'\t' -v hash="$digest" -v score="$start" '
                NR==1 {if($5!=hash || $3!=score)exit 1; a=$7;t=$8;u=$4}
                NR==2 {if($3!=score || $4!=u || a==$7 || t!=$8)exit 1}
                END {if(NR<3)exit 1}' "$files"
            tops[$i]=$(head -1 "$files" | cut -f8)
            parent=0
            if [[ $mode == normalized ]]; then parent=1; fi
            steps=$(awk -F'\t' -v parent="$parent" -v start="$start" -v final="$total" -v work="$work" '
                NR==1 {next}
                $2!=NR-2 || ($7!=1 && $24!="completed_declared_menu") || ($2==2 && $6!=parent) {bad=1}
                $12<=6000000000 {at=$13}
                $13<start && !first {first=$12}
                $2>=2 {step[$2]=$13}
                $2==4 {third=$12}
                END {if (bad || NR!=7 || $12!=work || $13!=final || !at || !third) exit 1
                     printf "%s\t%s\t%s\t%s\t%s\t%s\t%s",step[2],step[3],step[4],step[5],at,first?first:"-",third
                }' "$d-replay/lineage.tsv")
            tab "$g" "$i" "$mode" "$start" "$(head -1 "$files" | cut -f4)" "$steps" "$work" "$audit" "$intake" "$wall" "$cpu" "$(wc -l < "$files")" "$winner"
        done
    done
    [[ ${tops[1]} != "${tops[2]}" ]]
done
