#!/usr/bin/env bash
# Collect native rows only for independently checked trials. A completed
# verification may still report a censored comparison.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r16-startmat-tables.sh OUT_ROOT {partitions|horizons}' >&2; exit 1; }
H=$(realpath -e -- "$1")
case $2 in
    partitions)
        cd "$H/partitions"
        sha256sum --quiet -c SHA256SUMS
        awk -F'\t' 'BEGIN{OFS="\t"}
            NR==1 {print "case",$1,$2,$3,$4,$5,"literal_A","literal_B","normalized_A","normalized_B"}
            FNR>1 {name=FILENAME; sub(/\.tsv$/,"",name)
              print name,$1,$2,$3,$4,$5,NF==9?$6:"-",NF==9?$7:"-",NF==9?$8:"-",NF==9?$9:"-"
            }' late.tsv portfolio.tsv frontier.tsv donors.tsv trio.tsv;;
    horizons)
        runs=(late-horizon portfolio-horizon frontier-horizon frontier-reverse)
        rows=()
        for run in "${runs[@]}"; do
            (cd "$H/$run-replay" && sha256sum --quiet -c SHA256SUMS)
            rows+=("$H/$run-replay/summary.tsv")
        done
        awk 'NR==1 || FNR>1' "${rows[@]}";;
    *) exit 1;;
esac
