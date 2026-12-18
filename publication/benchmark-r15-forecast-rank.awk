# Exploratory inspection of the last d4 growth batch. Compute fresh
# ranks from pinned covariates, test against all four existing lists,
# and only then join the payments. No reranking based on labels.
BEGIN { FS=OFS="\t" }
function failure(reason){ print reason >"/dev/stderr"; bad=1; exit 1 }
FILENAME==ARGV[1] {
    if(FNR==1){m=NF-3;next}
    if($2!=3)next
    ids[++n]=$1
    bonus[n]=$3
    lo[n]=hi[n]=$4
    for(j=1;j<=m;++j){
        y=$(j+3)+0
        if(y<lo[n])lo[n]=y
        if(y>hi[n])hi[n]=y
        v[n,j]=y>0?y/1e11:0
    }
    delta[n]=$4+0
    next
}
function take(a,i,k,  j){
    chosen[a,i]=k
    for(j=1;j<=m;++j)total[a,j]+=v[i,j]
}
function forecast(    i,j,k,a,best,s,q,b){
    if(n<40)failure("expected 40 or more incidence rows")
    for(i=1;i<=n;++i){
        rank[i]=1
        for(j=1;j<=n;++j)rank[i]+=(delta[j]>delta[i]||(delta[j]==delta[i]&&j<i))
        order[rank[i]]=i
    }
    for(k=1;k<=32;++k)take(1,order[k],k)
    for(a=2;a<=4;++a){
        for(k=1;k<=24;++k)take(a,order[k],k)
        for(k=25;k<=32;++k){
            best=-1
            if(a==2)b=order[k+8]
            else for(i=1;i<=n;++i){
                if(rank[i]<=32||chosen[a,i])continue
                q=0
                for(j=1;j<=m;++j)q+=v[i,j]/(1+total[a,j])
                if(a==4)q*=1+bonus[i]
                if(q>best){best=q;b=i}
            }
            take(a,b,k)
        }
    }
    for(a=1;a<=4;++a)for(i=1;i<=n;++i)
        if((chosen[a,i]>0)!=((a,ids[i]) in sealed))failure("selection changed")
    verified=1
}
FILENAME!=ARGV[6] {
    for(j=2;j<=5;++j)if(FILENAME==ARGV[j])sealed[j-1,$1]=1
    next
}
FNR==1 {forecast()}
$1=="M"&&$2==frame {paid[$4]=$5;den[$4]=$6}
END{
    if(bad||!verified)exit 1
    print "frame","row","incidence_rank","anchor_ticks","minimum_ticks","maximum_ticks","spectral_bonus","direct","displaced","joint","spectral","payment_n","payment_d","weighted_deficit"
    for(k=1;k<=n;++k){
        i=order[k];id=ids[i]
        if(id in paid)
            print frame,id,k,delta[i],lo[i],hi[i],bonus[i],chosen[1,i]+0,chosen[2,i]+0,chosen[3,i]+0,chosen[4,i]+0,paid[id],den[id],sprintf("%.12g",delta[i]/1e11*paid[id]/den[id])
    }
}
