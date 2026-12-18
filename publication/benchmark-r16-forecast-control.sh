#!/usr/bin/env bash
# Post-hoc d1 audit. No portable outcome exists. Its prefit frame only
# carries row identities and the unchanged inherited feasible packing.
set -euo pipefail
export LC_ALL=C
(( $# == 6 )) || { echo 'usage: control R15 R16 FORECAST CPU NEW_DIR generate|CONTROL_DUAL' >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
e=$(realpath -e -- "$1")
s=$(realpath -e -- "$2")
d=$(realpath -e -- "$3")
taskset -cp "$4" $$ >/dev/null
mkdir -- "$5"
o=$(realpath -e -- "$5")
c=$s/complement/d1-control/run
h=$c/HISTORY.tsv
p=$s/complement/prefit/menu.tsv
rank=$d/cases/r16-d1-control-1
(cd -- "$rank";sha256sum --quiet -c PLAN.sha256 decision.sha256 inputs.sha256)
if [[ $6 == generate ]];then
    node "$e/contact/exact/recover.mjs" "$h" control "$o/control.dual" >"$o/control.log"
else
    cp -- "$6" "$o/control.dual"
fi
mkdir -p "$o"/{all/run,exact}
cp "$d/all/run/HISTORY.tsv" "$o/all/run"
cp "$d/audit/exact/all.dual" "$o/exact"
cd -- "$o"
sha256sum -- "$h" "$p" "$c/RESULT.json" "$here"/benchmark-r16-forecast-{control.sh,rank.awk,portable.cpp,union.cpp} \
    "$e/contact/exact/complements.dual" "$d/exact/portable" "$d/exact/verify" "$rank/PLAN.sha256" > inputs.sha256
"$d/exact/verify" "$h" control control.dual > control.tsv
"$d/exact/portable" "$o" "$e" "$h" "$p" > portable.tsv
# No portable payments are known. Omit these two cells from the report.
awk 'BEGIN{OFS=FS="\t"} $1=="portable"{$8=$9="NA"} {print}' portable.tsv > comparison.tsv
target=$(awk -F'\t' '$1=="R"&&$2==1{new[$4]=1} $1=="M"&&($4 in new){print $4}' "$h")
[[ $target == p26361 ]]
for arm in direct next joint near spectral attack-{joint,near,spectral};do
  if grep -Fqx "$target" "$rank/$arm.txt";then echo 'expected no admission' >&2;exit 1;fi
done
gawk -M -v target="$target" -v tag=control -f "$here/benchmark-r16-forecast-rank.awk" "$rank/prices.tsv" \
    "$e/contact/exact/complements.dual" "$d/audit/exact/all.dual" "$rank/BATCH.tsv" > rank.tsv
gawk -M '
  BEGIN{OFS=FS="\t";if(10^80+1==10^80)exit 2;print "row","numerator","denominator"}
  ARGIND==1&&$1==1{x[$2]=$3+0;den=$4+0;next}
  ARGIND==2&&$1=="R"&&$2==1{n++;z=($7+0)*den;split($9,c,",")
    for(j in c){split(c[j],h,":");if(!(h[1] in x))exit 1;z-=x[h[1]]*h[2]}
    if(z>0)print $4,z,den
  }
  END{if(n!=2578)exit 1}' control.dual "$p" > violating.tsv
sha256sum --quiet -c inputs.sha256
sha256sum -- *.tsv control.dual inputs.sha256 exact/all.dual all/run/HISTORY.tsv > SHA256SUMS
