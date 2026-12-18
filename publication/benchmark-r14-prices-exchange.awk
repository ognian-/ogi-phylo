# For a paid shape on two sites look for one exact substitute from before
# its birth or a switch on a four-cycle. Each witness stands on its own.
# All four rows debit one unit, have two coefficients of one, and have
# no private coordinates. A replacement preserves the entire primal load.
BEGIN { FS=OFS="\t" }
function fail(s){print s > "/dev/stderr"; invalid=1; exit 1}
function pairkey(u,v){return u<v ? u SUBSEP v : v SUBSEP u}
function lookup(u,v,t,   k,r){
    k=pairkey(u,v)
    if(!(k in first))return "-"
    r=first[k]
    return birth[r]<t?r:"-"
}
function switch_pair(a,b,c,d,   i,j) {
    i=lookup(a,c,birth[x]);j=lookup(b,d,birth[x])
    if(i=="-" || j=="-" || i==y || j==y)return 0
    if(pairkey(L[i],R[i])!=pairkey(a,c)||pairkey(L[j],R[j])!=pairkey(b,d))fail("bad pair")
    print id,t,x,num[t,x],den[t],y,num[t,y],i,j
    return 1
}
role=="birth" {
    if($1==id) {
        birth[$2]=$4+0
        mask[$2]=$7
    }
    next
}
role=="catalog" {
    if($1=="H")sites=$6
    if($1=="R"&&$7==$8&&$4~/^p/&&split($9,c,",")==2) {
        split(c[1],u,":");split(c[2],v,":")
        if(u[1]+0>=sites || v[1]+0>=sites || u[2]!=$8 || v[2]!=$8)next
        x=$4; L[x]=u[1]+0;R[x]=v[1]+0
        if(L[x]==R[x])fail("loop")
        k=pairkey(L[x],R[x])
        if(!(k in first) || birth[x]<birth[first[k]])first[k]=x
        if($5==4&&birth[x]>0)shape[x]=1
    }
    next
}
$1=="M"&&($2==-1&&incoming || $2>0&&generated) {
    t=offset+($2<0?0:$2)
    if($5<=0 || $6<=0 || $5>1000000000 || $6>1000000000)fail("integer scale")
    if(t in den && den[t]!=$6)fail("unequal mass denominators")
    den[t]=$6
    if(substr(mask[$4],t+1,1)!="1" || (t SUBSEP $4) in num)fail("payment mismatch")
    num[t,$4]=$5
    if($4 in L) paid[t,++n[t]]=$4
}
END {
    if(invalid)exit 1
    if(!sites)fail("missing catalogue")
    for(t=1;t<=last;t++){
        for(x in mask)if(substr(mask[x],t+1,1)=="1" && !((t SUBSEP x) in num))fail("missing payment")
        for(i=1;i<=n[t];i++){
            x=paid[t,i]
            if(!(x in shape))continue
            u0=lookup(L[x],R[x],birth[x])
            if(u0!="-"){print id,t,x,num[t,x],den[t],"-",0,u0,"-";continue}
            for(j=1;j<=n[t];j++){
                y=paid[t,j]
                if(y==x||num[t,y]<num[t,x])continue
                if(switch_pair(L[x],R[x],L[y],R[y]) || switch_pair(L[x],R[x],R[y],L[y]))break
            }
        }
    }
}
