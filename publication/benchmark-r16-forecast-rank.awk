# Integer comparisons for R15 exact prices and the fixed-denominator
# R16 panels. Use gawk -M, R15 witnesses exceed ordinary machine precision.
BEGIN { FS=OFS="\t"; if(10^80+1==10^80)exit 2 }
ARGIND==1 {
  if(FNR==1)next
  if(NF!=3)exit 2
  x[$1,$2]=$3+0;den[$1]=100000000000
  if($1>last)last=$1
  next
}
ARGIND==2||ARGIND==3 {
  if(FNR==1||($1==0&&ARGIND==2))next
  if(NF!=4)exit 2
  k=1-ARGIND
  x[k,$2]=$3+0
  den[k]=$4+0
  next
}
{
  if(NF!=11||$8!=1)exit 2
  ids[++n]=$4
  w[$4]=split($9,c,",")
  kind[$4]=$5
  for(k=-2;k<=last;k++){
    z=($7+0)*den[k]
    for(j in c){
      split(c[j],h,":")
      src=((k SUBSEP h[1]) in x)?k:0
      if(!((src SUBSEP h[1]) in x)||(k<0&&src!=k))exit 2
      z-=x[src,h[1]]*(h[2]+0)
    }
    value[$4,k]=z
    if(z!=den[k])unstable[$4]=1
    if(k>=0&&z!=den[k])filtered[$4]=1
    if(k>=0&&k<17&&z!=den[k])regular[$4]=1
    if(k==0&&z!=den[k])anchor[$4]=1
    if(z<=0)covered[$4]=1
  }
}
END{
  if(!(target in kind))exit 2
  for(i=1;i<=n;++i){id=ids[i];if(kind[id]==kind[target]&&w[id]==w[target]){++npairs;unique+=!unstable[id];always+=!covered[id];na+=!anchor[id];rg+=!regular[id];fl+=!filtered[id];if(id==target){pos=unique;an=na;rgp=rg;flp=fl}}}
  print "menu","price","deficit_n","deficit_d","higher","ties","rank","normalized_higher","normalized_ties","normalized_rank","pair_higher","pair_ties","pair_rank","pairs","violates_all","constant_one","rank_among_constant","anchor_one","anchor_pos","regular_one","regular_pos","attacked_one","attacked_pos"
  for(k=-2;k<=last;k++){
    z=value[target,k]
    more=ties=normal=nt=pair=pt=0
    for(i=1;i<=n;++i){
      id=ids[i]
      if(id==target){rank=1+ties;nr=1+nt;pr=1+pt}
      if(kind[id]!=kind[target])continue
      v=value[id,k]
      more+=(v>z);ties+=(v==z)
      normal+=(v*w[target]>z*w[id]);nt+=(v*w[target]==z*w[id])
      if(w[id]==w[target]){pair+=(v>z);pt+=(v==z)}
    }
    print tag,(k<0?(k==-2?"union":"complements"):k),z,den[k],more,ties,more+rank,normal,nt,normal+nr,pair,pt,pair+pr,npairs,always,unique,(unstable[target]?"NA":pos),na,(anchor[target]?"NA":an),rg,(regular[target]?"NA":rgp),fl,(filtered[target]?"NA":flp)
  }
}
