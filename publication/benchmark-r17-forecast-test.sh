#!/usr/bin/env bash
# Replay checks after scoring. Never modify frozen input or output files.
set -euo pipefail
export LC_ALL=C
(( $# == 3 )) || { echo 'usage: test AUDITS_ROOT R16_ARCHIVE CPU' >&2; exit 1; }
d=$(realpath -e -- "$1")
r=$(realpath -e -- "$2/projections/checked80/support")
taskset -cp "$3" $$ >/dev/null
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
cd "$scratch"
for folder in "$d"/{audit16,audit17,oracle16,oracle17,shared} "$d"/audit17/{history,slack,paid,plain,periodic,split,carry,reset};do
  (cd "$folder" && sha256sum --quiet -c SHA256SUMS)
done
for dir in "$d"/r16/*/;do
   path=$(tail -1 "$dir/prefix.txt")
   archive="$r/$(basename "$(dirname "$path")")"
   cmp <(awk '{print $1,split($1,v,","),($5>0)+0,$3}' "$dir/before.tsv"|sort) <(sort "$archive")
done
plan=$d/r16/repeat-stagger-16
prior=$(tail -1 "$plan/prefix.txt")
future=$(awk '$1=="history"{print $3}' "$d/roster17.tsv")
cp "$plan"/*.tsv .
"$d/forecast" score history "$prior" "$future" >check.tsv
cmp check.tsv "$d/audit17/history/history.tsv"
if "$d/forecast" score before "$future" "$prior" >error 2>&1;then exit 1;fi
grep -q 'chronology' error
head -1 256-paid.tsv >>256-paid.tsv
if "$d/forecast" score history "$prior" "$future" >error 2>&1;then exit 1;fi
grep -q 'invalid slate' error
tail -n+2 "$plan/256-paid.tsv" >256-paid.tsv
if "$d/forecast" score history "$prior" "$future" >error 2>&1;then exit 1;fi
grep -q 'forgot active support' error
cp "$plan/256-paid.tsv" .
awk 'NR==FNR{seen[$1]=1;next} !($1 in seen){print $1,1,1,1;exit}' \
   256-history.tsv before.tsv | tr ' ' '\t' >extra
cat extra >>256-history.tsv
if "$d/forecast" score history "$prior" "$future" >error 2>&1;then exit 1;fi
grep -q 'memory budget' error
for panel in 16 17;do
   gawk '
    FNR==1 {next}
    ARGIND==1 {
       if($11+$12!=$10 || $13!=100000000 || $15!=int(($12+$13-1)/$13)) exit 1
       r[$1,$3,$4,$2]=$11
       if($2=="participant" && r[$1,$3,$4,"all"]<$11) exit 1
       if($2=="all" && $14==$15) survives[$1,$3,$4]=1
       if($3=="paid" && $4==256 && $2=="all") n[$1]=$5
    }
    ARGIND==2 {if(n[$1]!=$4 || $5>$6 || $6>$4 || $7!=$3+$6 || $9>=$8) exit 1}
    ARGIND==3 {if($5>$4 || ($5<$4 && survives[$1,$2,$3]))exit 1}
   ' "$d/audit$panel/ablations.tsv" "$d/oracle$panel"/{minimum,compulsory}.tsv
done
printf 'Replay integrity, archived supports, chronology, slate integrity and loss arithmetic checked.\n'
