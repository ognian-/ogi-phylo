#!/usr/bin/env bash
# Require an exact production match before interpreting the additional
# signed slack observations emitted by the separately compiled observer.
set -euo pipefail
export LC_ALL=C
(( $# == 2 )) || { echo 'usage: benchmark-r16-repair-probe-audit.sh MAIN OBSERVER' >&2; exit 2; }
probe=$(realpath -e -- "$2")
cd "$1"
for d in . "$probe"; do
    (cd "$d"; sha256sum --quiet -c result.sha256 files.sha256 inputs.sha256)
done
stable() {
    awk -F'\t' 'NR==1{for(i=1;i<=NF;i++)if($i=="elapsed_ns")j=i}
       {if(!j)exit 1; $j=0;print}' "$1"
}
for file in panel.tsv summary.tsv; do
    cmp <(stable "$file") <(stable "$probe/$file")
done
cmp events.tsv "$probe/events.tsv"
cmp replay/proof.txt "$probe/replay/proof.txt"
awk -F'\t' '
BEGIN {OFS="\t"}
# Exact retrospective set cover for the first 16 rejections. Branch
# on the uncovered point with the fewest distinct supports. State is
# the bit mask of points still to exclude. Costs count inequalities,
# excluding dependencies, already active rows and all earlier solves.
function cover(a,left,   i,j,best,point,s,m,t,u,bit,x) {
  if(!left)return 0
  if((a,left) in memo)return memo[a,left]
  for(i=1;2^(i-1)<=left;i++)
    if(int(left/2^(i-1))%2 && (!point || options[a,i]<options[a,point]))point=i
  best=17
  for(j=1;j<=options[a,point];j++){
    s=choice[a,point,j]; m=left
    for(bit=1;bit<=s;bit*=2)if(int(s/bit)%2 && int(left/bit)%2)m-=bit
    x=1+cover(a,m)
    if(x<best)best=x
    if(best==1)break
  }
  return memo[a,left]=best
}
FILENAME==ARGV[1] {
  if(FNR==1){for(i=1;i<=NF;i++)k[$i]=i; next}
  names[++n]=$1; count[$1]=$k["excluded"]; hits[$1]=$k["violations"]
  next
}
FILENAME==ARGV[2] {
  if(FNR==1)next
  total=$3; active[$1,$2]=$4; first[$1,$2]=$5; found[$1,$2]=$6
  admitted[$1,$2]=$14; next
}
FNR==1 {if($0!="arm\tevent\trow\tactive\trhs\tdivisor\tdeficit_signed")exit 1; next}
{
  a=$1; e=$2; r=$3
  if(NF!=7 || !(a in count) || e<1 || e>count[a] || r>=total ||
     $4!~/^[01]$/ || $5!~/^[0-9]+$/ || $6!~/^[1-9][0-9]*$/ || $7!~/^-?[0-9]+$/)exit 1
  if(e!=completed[a]+1 || r!=cursor[a]++)exit 1
  pin="d"$5"/"$6
  if(r in rows && rows[r]!=pin)exit 1
  rows[r]=pin
  if(kept[a,r] && !$4)exit 1
  if($4) {
    kept[a,r]=1
    if(hit[a,r,e-1])retained[a,e-1]++
    if($7>0)exit 1
    live[a,e]++
  }
  if($7>0){
    if(e<=16)signature[a,r]+=2^(e-1)
    if(!positive[a,e])earliest[a,e]=r+1-live[a,e]
    positive[a,e]++; actual[a]++
    if(!repeats[a,r]++)unique[a]++
    for(i=1;i<e;i++)
      if(hit[a,r,i] && !shared[a,i,e]++)pairs[a]++
    hit[a,r,e]=1
  }
  if(cursor[a]==total){cursor[a]=0;completed[a]++}
}
END {
  if(!total || n!=4)exit 1
  print "arm","rejections","hits","distinct_rows","repeat_hits","overlapping_pairs","event_pairs","cover_events","minimum_rows","common_to_cover","common_to_all"
  for(j=1;j<=n;j++){
    a=names[j]
    if(cursor[a] || completed[a]!=count[a] || actual[a]+0!=hits[a] || (a=="all" && pairs[a]))exit 1
    for(i=1;i<=count[a];i++){
      if(i<=16 && (positive[a,i]!=found[a,i] || live[a,i]!=active[a,i] ||
          earliest[a,i]!=first[a,i]))exit 1
      if(i<count[a] && (retained[a,i]<1 || (i<=16 && retained[a,i]<admitted[a,i])))exit 1
    }
    cap=count[a]<16?count[a]:16; common=full=0
    for(r=0;r<total;r++){
      if(count[a] && repeats[a,r]==count[a])full++
      s=signature[a,r]
      if(cap && s==2^cap-1)common++
      if(s && !seen[a,s]++)
        for(i=1;i<=cap;i++)
          if(int(s/2^(i-1))%2)choice[a,i,++options[a,i]]=s
    }
    minimum=cover(a,2^cap-1)
    if(minimum>cap || (a=="all" && minimum!=cap))exit 1
    print a,count[a],hits[a],unique[a]+0,hits[a]-unique[a],pairs[a]+0,count[a]*(count[a]-1)/2,cap,minimum,common,full
  }
}' summary.tsv events.tsv slacks.tsv >overlap.tmp
mv overlap.tmp overlap.tsv
# Rank using the first point only. For later rejections the active mask
# is known before solving, so remove those rows before comparing rules.
# Each current hit indicator is used only to score its predetermined rank.
awk -F'\t' '
BEGIN {
  OFS="\t"
  print "arm","future_events","eligible_events","physical_hits","strongest_hits","tied_expected_hits","uniform_expected_hits"
}
function finish_event(){
  if(event<2)return
  future++
  if(pool){
    eligible++
    physical+=first
    strongest+=top
    tied+=wins/ties
    uniform+=hits/pool
  }
}
function finish_arm(){
  if(arm!="")print arm,future+0,eligible+0,physical+0,strongest+0,tied+0,uniform+0
  delete initial; delete divisor
  future=eligible=physical=strongest=tied=uniform=0
}
NR==1 {next}
$1!=arm || $2!=event {
  finish_event()
  if($1!=arm)finish_arm()
  arm=$1; event=$2; pool=hits=ties=wins=0
}
event==1 {
  if($7>0){initial[$3]=$7; divisor[$3]=$6}
  next
}
!$4 && ($3 in initial) {
  i=$3; hit=($7>0)
  if(!pool)first=hit
  if(pool && (initial[i]*divisor[best]>=2^53 || initial[best]*divisor[i]>=2^53))exit 1
  cmp=pool?initial[i]*divisor[best]-initial[best]*divisor[i]:1
  if(cmp>0){best=i;top=hit;ties=wins=0}
  if(cmp>=0){ties++;wins+=hit}
  pool++; hits+=hit
}
END {finish_event(); finish_arm()}' slacks.tsv >initial.tmp
mv initial.tmp initial.tsv
cmp <(cut -f1 overlap.tsv) <(cut -f1 initial.tsv)
paste overlap.tsv <(cut -f2- initial.tsv) >geometry.tsv
# The two single-row policies have identical first assignments in this
# panel. Check the deficits before measuring common hits retrospectively.
awk -F'\t' '
BEGIN{OFS="\t"}
$1=="first" || $1=="light" {
  if(!$3)visits++
  if($7>0)hit[$3]++
  if($2==1){
    if($1=="first"){num[$3]=$7;den[$3]=$6;if($7/$6>high)high=$7/$6}
    else if($7!=num[$3] || $6!=den[$3])exit 1
  }
}
END{
  for(r in hit) {
    common=hit[r]==visits
    intersection+=common
    if(num[r]/den[r]==high){ties++;predicted+=common}
  }
  print "visits","common_rows","maximum","top_ties","top_common"
  print visits,intersection+0,high,ties+0,predicted+0
}' slacks.tsv >single.tmp
mv single.tmp single.tsv
sha256sum -- slacks.tsv overlap.tsv initial.tsv geometry.tsv single.tsv result.sha256 "$probe/result.sha256" >observation.sha256
sha256sum --quiet -c observation.sha256
