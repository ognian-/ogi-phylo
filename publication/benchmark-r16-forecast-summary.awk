# Aggregate event-level predictions. A row is an appearance of a
# positive candidate at one event, not a unique catalogue key.
BEGIN {
  OFS=FS="\t"
  print "case","scope","method","decisions","evaluated","positives","mean_first","mrr","hit1","hit8","hit64"
}
FNR==1 {if($1!="case"||NF!=11)exit 1;next}
{
  if(NF!=11||($8>0)!=($7>0)||$11>$7||$8>$6||$9>$10||$10>$11)exit 1
  k=$1 OFS $4 OFS $5
  if(!seen[k]++)order[++n]=k
  if($7>0){
    ++decisions[k]
    pos[k]+=$7
    first[k]+=$8
    rr[k]+=1/$8
    a[k]+=$9
    b[k]+=$10
    c[k]+=$11
  }
}
END{
  for(i=1;i<=n;++i){
    k=order[i]
    ndec=decisions[k]+0
    print k,seen[k],ndec,0+pos[k],(ndec?first[k]/ndec:"NA"),(ndec?rr[k]/ndec:"NA"),0+a[k],0+b[k],0+c[k]
  }
}
