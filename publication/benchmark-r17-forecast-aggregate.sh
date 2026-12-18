#!/usr/bin/env bash
# Keep no-price openings, same-parent settings and two-step continuations separate.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: aggregate AUDITS_ROOT NEW_DIR' >&2; exit 1; }
input=$(realpath -e -- "$1")
mkdir -- "$2"
cd -- "$2"
for key in trials scores ablations minimum ingredients compulsory;do
   case "$key" in
      trials|scores|ablations) kind=audit;;
      *) kind=oracle;;
   esac
   gawk -v OFS='\t' 'NR==1{print "panel",$0} FNR>1{print (ARGIND==1?"R16":"R17"),$0}' \
      "$input/${kind}16/$key.tsv" "$input/${kind}17/$key.tsv" >"r17-forecast-$key.tsv"
done
gawk '
BEGIN {
  OFS="\t"
  print "group","slots","method","trials","paid","new","dormant","hits","first","first_hits","returns","return_hits","joined","joined_hits","crossings","kept","lost_n","participant_kept","participant_lost_n","compulsory","compulsory_hits"
}
FNR==1{next}
ARGIND==1{
  label[$2]=$1=="R16"?($3?"R16-warm":"R16-no-price"):($2=="carry"||$2=="reset"?"R17-continuations":($2=="split"?"R17-split":"R17-siblings"))
  next
}
{
  a=label[$2]
  if(!a) exit 1
}
ARGIND==2{
  k=a OFS $4 OFS $3
  n[k]++
  paid[k]+=$13
  fresh[k]+=$14
  dormant[k]+=$15
  hit[k]+=$16
  first[k]+=$17
  fh[k]+=$18
  joined[k]+=$19
  jh[k]+=$20
}
ARGIND==3{
  k=a OFS $5 OFS $4
  if($3=="all"){
    cross[k]++
    kept[k]+=$15==$16
    loss[k]+=$12
  }else{
    pkept[k]+=$15==$16
    ploss[k]+=$12
  }
}
ARGIND==4{
  k=a OFS $4 OFS $3
  compulsory[k]+=$5
  c_hit[k]+=$6
}
END {
  PROCINFO["sorted_in"]="@ind_str_asc"
  for(k in n) print k,n[k],paid[k],fresh[k],dormant[k],hit[k],first[k],fh[k],dormant[k]-first[k],hit[k]-fh[k],joined[k],jh[k],cross[k]+0,kept[k]+0,loss[k]+0,pkept[k]+0,ploss[k]+0,compulsory[k]+0,c_hit[k]+0
}' r17-forecast-{trials,scores,ablations,compulsory}.tsv >r17-forecast-summary.tsv
for table in shared ranks;do
   cp -- "$input/shared/$table.tsv" "r17-forecast-$table.tsv"
done
sha256sum r17-forecast-*.tsv > SHA256SUMS
