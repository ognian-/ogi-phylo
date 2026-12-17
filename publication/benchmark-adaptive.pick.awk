# The opening scores have already passed independent replay. Only a
# checked lower bound can take priority over a different integer score.
BEGIN {
    OFMT="%.0f"; FS=OFS="\t"
    label[1]="classic"; label[2]="early"; label[3]="challenger"
    for (i=1;i<=3;i++) rank[label[i]]=i
}
function bad(s) {print "invalid opening: " s >"/dev/stderr"; fail=1; exit 1}
# Native counters can exceed the exact integer range of binary64. Multiply
# decimal strings digit by digit before comparing advisory ratios.
function mul(x,y,    i,j,d,carry,result,a) {
    for(i=length(x);i;i--)
        for(j=length(y);j;j--)
            a[i+j]+=substr(x,i,1)*substr(y,j,1)
    result=""
    for(i=length(x)+length(y);i;i--) {
        d=a[i]+carry
        result=(d%10) result
        carry=int(d/10)
    }
    sub(/^0+/,"",result)
    return result==""?"0":result
}
function ratio(a,b,c,d,    x,y) {
    if (b==0) b=1
    if (d==0) d=1
    x=mul(a,d); y=mul(c,b)
    if(length(x)!=length(y))return length(x)>length(y)?1:-1
    return ("x" x > "x" y) - ("x" x < "x" y)
}
function prefer(x,y,    cmp) {
    if (y=="") return 1
    if (lb[x]!=lb[y]) return lb[x]>lb[y]
    cmp=ratio(gain[x],work[x],gain[y],work[y])
    if (cmp) return cmp>0
    cmp=ratio(num[x],den[x],num[y],den[y])
    if (cmp) return cmp>0
    return rank[x]<rank[y]
}
FNR==1 {next}
{
    if(!id)id=$1
    a=$2; s=a; isprobe=sub(/^probe-/,"",s)
    if($1!=id || !(s in rank) || seen[a]++ || $4!="-" || $5<$8 || (isprobe&&!probe) ||
       $3!=(isprobe?s:"-")) bad("unexpected trial")
    if ($5!~/^[0-9]+$/ || $8!~/^[0-9]+$/ || $9!~/^[0-9]+$/ || $10!~/^[0-9]+$/ ||
        $12!~/^[0-9]+$/ || $23=="")bad("invalid price or missing proof")
    if(isprobe && (!seen[s] || $8!=endpoint[s] || $24!=receipt[s]))bad("probe prior")
    endpoint[a]=$5; receipt[a]=$23
    if(!isprobe)start[s]=$8
    cost[s]+=$12
    if(!probe || isprobe) {
        bank[s]=a; lb[s]=$5; proof[s]=$23
        gain[s]=$5-$8; num[s]=$10>0?$9:"0"; den[s]=$10
    }
}
END {
    if(fail)exit 1
    for(i=1;i<=3;i++) {
        x=label[i]
        if(!seen[x] || bank[x]=="")bad("missing trajectory " x)
        if(cost[x]<=0)bad("no cumulative work")
        work[x]=sprintf("%.0f",cost[x])
        if(prefer(x,pick))pick=x
        if(owner=="" || endpoint[x]>endpoint[owner])owner=x
    }
    for(i=1;i<=3;i++) {
        x=label[i]
        if(lb[x]>endpoint[owner])owner=bank[x]
        if(x==pick)continue
        if(prefer(x,second))second=x
        if(proof[x]!=proof[pick] && prefer(x,donor))donor=x
    }
    if(donor=="")donor=second
    if(signals!="")for(i=1;i<=3;i++) {
        x=label[i]
        print id,x,bank[x],start[x],endpoint[x],lb[x],gain[x],work[x],num[x],den[x],(x==pick),(x==donor) >> signals
    }
    print id,bank[pick],bank[donor],owner,endpoint[owner],gain[pick],work[pick],num[pick],den[pick],\
        lb[donor],gain[donor],work[donor],num[donor],den[donor],proof[pick],proof[donor],(proof[pick]!=proof[donor])
}
