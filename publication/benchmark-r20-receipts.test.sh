#!/usr/bin/env bash
# Synthetic nominations from R19 tables. These tests run without any
# archives and cannot create a receipt, qualify a launch or modify a pin.
set -euo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
source "$here/benchmark-r20-receipts.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd -- "$tmp"
source_dir=$here
# Do not compare synthetic rows with any real published results.
cp -- "$here"/{benchmark-r20-release.awk,R20-budgets.tsv,R20-public.tsv} .
here=$tmp
for mode in "${modes[@]}"; do
    for panel in "${panels[@]}"; do
        dir=$tmp/attempts/$mode/$panel
        mkdir -p "$dir"
        awk -F '\t' -v m="$mode" -v p="$panel" -v f="$dir/launches.tsv" '
          BEGIN{OFS=FS;print "case","trial","mode","panel","founder_sha256","founder_name" > f}
          ARGIND==1{lower[$1]=$7;native[$1]=$8;next}
          ARGIND==2{for(i=1;i<=6;++i)defaults[i]=$i;next}
          FNR==1{print;next}
          $1=="Startmat"{next}
          {if(m=="public"){
              $2="1234" substr($2,5)
              for(i=1;i<=5;++i)$(i+3)=defaults[i]
              $60=defaults[6]
           }
           $13=lower[$1];$14=native[$1];$22=$18-$13
           $24=($22<0?"FAIL":"PASS");$25=($18<$14?"FAIL":"PASS");$26=$24
           print $1,$2,m,p,$54,(p=="cold"?"witness.pb":$2 ".pb") >> f
           print}' "$pin" R20-public.tsv "$source_dir/R19-$panel-runs.tsv" > "$dir/runs.tsv"
        check_panel "$dir" "$mode" "$panel"
    done
done
check_trials "$tmp/attempts" 2> "$tmp/scores"
[[ $(grep -c '20/20 verified, 7/10 pairs' scores) == 2 ]]
select_receipts > selection
[[ $(grep -c retained selection) == 10 ]]
nominate() {
    local file=$tmp/attempts/$1/$2/runs.tsv
    awk -F '\t' -v k="$3" -v lower="$4" -v tree="$5" -v owner="${6:-certificate}" '
      BEGIN{OFS=FS}
      $1==k {
        $16=$19=tree;$18=lower;$20=tree-lower;$21=tree-$12;$22=lower-$13;$27=owner
        $23=($21>0?"FAIL":"PASS");$24=($22<0?"FAIL":"PASS");$25=(lower<$14?"FAIL":"PASS")
        $26=($23=="PASS"&&$24=="PASS"?"PASS":"FAIL")
      }
      {print}' "$file" > temp
    mv temp "$file"
    check_panel "$tmp/attempts/$1/$2" "$1" "$2"
}
nominate public cold d1 11015 11871
nominate public repeat d1 11001 11870
nominate comparison cold d1 11001 11870
nominate public cold d4 11058 14227
nominate comparison cold d4 11059 14227 evidence
nominate comparison repeat d4 11059 14227
nominate comparison repeat d3 8011 9364
nominate public cold d10 620 628
select_receipts > selection
[[ $(row selection d1) == "$(tab d1 public/repeat/d1/solution/certificate 11001 11870)" ]]
[[ $(row selection d4) == "$(tab d4 comparison/cold/d4/solution/evidence 11059 14227)" ]]
[[ $(row selection d3) == "$(tab d3 comparison/repeat/d3/solution/certificate 8011 9364)" ]]
[[ $(row selection d10) == "$(tab d10 retained 621 629)" ]]
# Drop a failed launch from nomination even if it left all its files.
dir=$tmp/attempts/public/repeat
sed -i '/^d1\t/s/\tbounded\t/\tINVALID_COST\t/' "$dir/runs.tsv"
check_panel "$dir" public repeat
select_receipts > selection
[[ $(row selection d1 | cut -f2) == comparison/cold/d1/solution/certificate ]]
if (check_panel "$dir" public cold) 2>/dev/null; then die 'accepted reversed panel'; fi
sed -i '/^d1\t/d' "$dir"/{runs,launches}.tsv
if (check_panel "$dir" public repeat) 2>/dev/null; then die 'accepted missing case'; fi
echo 'R20 receipt nominations passed'
