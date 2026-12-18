# Count the payment opportunities omitted when only site hints are available.
# Run on the extracted panel.tsv after the scorer has checked matching prefixes.
BEGIN {
  OFS="\t"
  print "name","case","old_activated","old_site","new_paid_rows","new_paid_site","new_paid_incidence","new_paid_cuts"
}
function scan(file, first,     head,n,sites,np,paid,i,j,a,occ,row,old,kind) {
  if ((getline head <file)!=1) exit 1
  split(head,a," ")
  if (a[1]!="BANK") exit 1
  sites=a[2]; n=a[4]; np=a[5]; paid=a[6]
  if(first){n0=np;nc0=n-np}
  for(i=0;i<n;++i) {
    if((getline head <file)!=1)exit 1
    if(first)continue
    split(head,a," ")
    kindOf[i]=a[1]
    siteOnly[i]=1
    for(j=6;j<6+2*a[5];j+=2)if(a[j]+0>=sites+0){siteOnly[i]=0;break}
  }
  for(i=0;i<paid;++i) {
    if((getline head <file)!=1)exit 1
    split(head,a," ")
    row=a[1]+0
    if(row<0||row>=n)exit 1
    if(first){oldPaid[row]=1;continue}
    if(seen[row]++)continue
    if(row<n0 || (row>=np && row<np+nc0)) {
      old=row<n0?row:row-np+n0
      if(!(old in oldPaid)){++activated;oldSite+=siteOnly[row]}
    } else {
      ++added
      addSite+=siteOnly[row]
      incidence+=(kindOf[row]==3)
      cuts+=(kindOf[row]==100)
    }
  }
  close(file)
}
NR>1 && $1~/^future_/ {
  delete oldPaid;delete kindOf;delete siteOnly;delete seen
  activated=oldSite=added=addSite=incidence=cuts=0
  scan("banks/" $3,1)
  scan("banks/" $4,0)
  print $1,$2,activated,oldSite,added,addSite,incidence,cuts
}
