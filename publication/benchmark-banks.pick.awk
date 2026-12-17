# The opening scores have already passed independent replay. Only a
# checked lower bound can take priority over a different integer score.
BEGIN {
    FS=OFS="\t"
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
    cmp=ratio(num[x],den[x],num[y],den[y])
    if (cmp) return cmp>0
    cmp=ratio(gain[x],work[x],gain[y],work[y])
    if (cmp) return cmp>0
    return rank[x]<rank[y]
}
FNR==1 { next }
{
    if ($2=="old") next
    if (!id) id=$1
    x=$2
    if ($1!=id || !(x in rank) || seen[x]++ || $3!="-" || $4!="-" || $5<$8) bad("unexpected trial")
    if ($5!~/^[0-9]+$/ || $8!~/^[0-9]+$/ || $9!~/^[0-9]+$/ || $10!~/^[0-9]+$/ ||
        $14!~/^[0-9]+$/ || $23=="") bad("invalid price or missing proof")
    lb[x]=$5; num[x]=$10>0?$9:"0"; den[x]=$10; gain[x]=$5-$8; work[x]=$14; proof[x]=$23
    if (!work[x] && gain[x]) bad("gain with no discovery work")
}
END {
    if(fail)exit 1
    for(i=1;i<=3;i++) {
        x=label[i]
        if(!seen[x])bad("missing " x)
        if(prefer(x,pick))pick=x
        if(owner=="" || lb[x]>lb[owner])owner=x
    }
    for(i=1;i<=3;i++) {
        x=label[i]
        if(x==pick)continue
        if(prefer(x,second))second=x
        if(proof[x]!=proof[pick] && prefer(x,donor))donor=x
    }
    if(donor=="")donor=second
    print id,pick,donor,owner,lb[owner],num[pick],den[pick],gain[pick],work[pick],lb[donor],\
          num[donor],den[donor],gain[donor],work[donor],proof[pick],proof[donor],(proof[pick]!=proof[donor])
}
