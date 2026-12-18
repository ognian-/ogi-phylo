# Post-hoc family quota comparison. Compute choices before reading mass.
# Costs are ticks of the admitted packing denominator. Reject if a
# reconstructed integer is too large for exact binary64 representation.
BEGIN{FS=OFS="\t"}
function fail(msg){print msg >"/dev/stderr";bad=1;exit 1}
function exact(v){if(v<0||v>=4503599627370496||int(v)!=v)fail("integer range");return v}
function gcd(a,b,  r){while(b>0){r=a%b;a=b;b=r}return a}
FILENAME==ARGV[1] {
    if(FNR==1)next
    i=++n;id[i]=$1;inc[i]=($2==3);margin[i]=$4+0
    lo[i]=hi[i]=margin[i]
    for(j=5;j<=NF;++j){
        if($j+0<lo[i])lo[i]=$j+0
        if($j+0>hi[i])hi[i]=$j+0
    }
    sites+=inc[i];positive+=inc[i]&&margin[i]>0;robust+=inc[i]&&lo[i]>0
    next
}
FILENAME==ARGV[2]{keep["balanced",$1]=1;next}
FILENAME==ARGV[3]{
    if($8!=1||$9~/:-/)fail("unsafe deletion")
    rhs[$4]=exact($7)
    next
}
function plan(arm,  p,k,b,i,z,u){
    for(k=1;k<=64;++k){
        b=0
        for(i=1;i<=n;++i)if(!keep[arm,id[i]]){
            z=inc[i]&&(arm=="incidence"||(arm=="positive"&&margin[i]>0)||(arm=="universal"&&lo[i]>0)||(arm=="flat"&&lo[i]>0&&hi[i]-lo[i]<=1000))
            if(!b||z>u||(z==u&&margin[i]>margin[b])){b=i;u=z}
        }
        if(!b)fail("not enough rows")
        keep[arm,id[b]]=1
    }
}
FNR==1{
    h=split("balanced global incidence positive universal flat",arms," ")
    for(k=2;k<=h;++k)plan(arms[k])
}
$1=="F"&&$2==frame{charge=exact($8);den=exact($9)}
$1=="M"&&$2==frame&&($4 in rhs){
    d=gcd($5,$6);part=$6/d
    if(den%part)fail("non-integral weight")
    mass[$4]=exact(($5/d)*(den/part));++paid
}
END{
    if(bad||!den)exit 1
    for(k=1;k<=h;++k){
        arm=arms[k];count=hits=omitted=size=0
        for(i=1;i<=n;++i){
            if(keep[arm,id[i]]){
                count+=inc[i];hits+=mass[id[i]]>0;++size
            }else omitted=exact(omitted+rhs[id[i]]*mass[id[i]])
        }
        if(size!=64)fail("quota")
        print label,arm,sites,positive,robust,count,paid+0,hits,sprintf("%.0f",charge-omitted),den
    }
}
