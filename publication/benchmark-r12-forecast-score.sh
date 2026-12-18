#!/usr/bin/env bash
# Score an immutable extracted panel. No optimizer or certifier is invoked.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
(($#==2)) || { echo "usage: $0 EXTRACTED NEW_DIR" >&2; exit 1; }
input=$(realpath -e -- "$1")
mkdir -- "$2"
out=$(realpath -e -- "$2")
(cd "$input" && sha256sum --quiet -c panel.sha256)
cd "$out"
sha256sum -- "$input"/{panel.sha256,panel.tsv,extraction.tsv} "$here"/benchmark-r12-forecast{.cpp,-score.sh} > inputs.sha256
ln -s -- "$input/banks" banks
cp -- "$input/panel.tsv" .
awk -F '\t' 'NR>1 {if(NF!=6 || seen[$1]++ || $3==$4 || (id[$3]!="" && id[$3]!=$2))exit 1;id[$3]=$2}' panel.tsv
"${CXX:-g++}" -std=c++20 -O3 -Wall -Wextra -Wpedantic "$here/benchmark-r12-forecast.cpp" -o analyze
./analyze > cost.tsv 2>analysis.log
awk -F '\t' 'NR>1 {n++; work+=$3; if($4>peak)peak=$4; cpu+=$5+$6; elapsed+=$7}
  END { print "distinct_states\tload_work\tmax_rss_kib\tcpu_s\tsummed_wall_s"
        printf "%d\t%.0f\t%d\t%.6f\t%.6f\n",n,work,peak,cpu/1e6,elapsed/1e9 }' "$input/extraction.tsv" > intake.tsv
(cd "$input" && sha256sum --quiet -c panel.sha256)
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv inputs.sha256 analyze > results.sha256
awk -F '\t' 'NR==1 || $3=="macro"' summary.tsv
