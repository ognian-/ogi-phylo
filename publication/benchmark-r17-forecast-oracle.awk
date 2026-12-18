# Post-hoc. Minimum number of dormant identities required to preserve this
# particular payment under the primary direct-bonus substitution. One row
# may reference several identities. Its charge disappears at most once.
function number(i,a) {split($i,a,"="); return a[2]+0}
function must(ok) { if(!ok){bad=1;print "oracle mismatch",FILENAME,FNR > "/dev/stderr";exit 1} }
function solve(j,cost,count,k,r,delta) {
    if(cost>=eps || count>best) return
    if(j==n) {
        if(count<best || cost<loss) {
            delete winner
            for(k in include) winner[k]=1
            best=count
            loss=cost
        }
        return
    }
    k=key[j]
    # Skip first unless omitting it alone reaches the failure threshold.
    if(solo[k]<eps) {
        delta=0
        for(r in rows[k]) if(!omitted[r]++) delta+=value[r]
        solve(j+1,cost+delta,count)
        for(r in rows[k]) omitted[r]--
    }
    include[k]=1
    solve(j+1,cost,count+1)
    delete include[k]
}
BEGIN { scale=100000000; OFS="\t"; n=0 }
ARGIND==1 {
    old[$1]=1
    prior[$1]=$4
    incidence[$1]=$5
    info[$1]=$6 OFS $7
    if($3){mandatory++; print $1 > keep}
    else univ[++nu]=$1
    next
}
FNR==1 {
    for(i=3;i<=NF;i++){split($i,p,"="); h[p[1]]=p[2]+0}
    must(scale%h["hybrid_denominator"]==0 && h["lower_bound"]==bound)
    eps=h["hybrid_numerator"]*(scale/h["hybrid_denominator"])-(bound-1)*scale
    must(eps>0 && eps<=scale)
    next
}
$1=="topology_certify_weight_row" {
    if(number(5)==0 && number(4)>=2 && number(4)<=32 && number(10)>0 && number(9)>0 && number(9)%number(10)==0)
        width[number(3)]=number(4)
}
$1=="topology_certify_weight_site" {
    id=number(3)
    if(id in width) {
        if(number(6)!=number(7)){delete width[id];next}
        support[id]=support[id] (number(4)?",":"") number(5)
    }
}
$1=="topology_certify_hybrid" && number(6)>0 && ($4=="kind=t" || $4=="kind=r") {
    r=number(3)
    must(number(7)>0 && scale%number(7)==0)
    value[r]=number(5)*number(6)*(scale/number(7))
    must(value[r]>0 && value[r]<1e11)
    delete ids
    sub(/^terms=/,"",$8)
    m=split($8,terms,",")
    for(i=1;i<=m;i++){
        must(split(terms[i],p,":")==2)
        ids[p[1]]=ids[p[2]]=1
    }
    for(id in ids) {
        k=support[id]
        must(id in width && split(k,s,",")==width[id])
        if(k in old) rows[k][r]=1
    }
}
END {
    if(bad) exit 1
    # Visit keys in the frozen physical order even if hash iteration differs.
    for(i=1;i<=nu;i++) {
        k=univ[i]
        if(k in rows) {
            key[n++]=k
            for(r in rows[k]) solo[k]+=value[r]
            compulsory+=(solo[k]>=eps)
        }
    }
    must(n<=24)
    best=n+1
    solve(0,0,0)
    must(best<=n && length(winner)==best)
    for(i=0;i<n;i++) {
        k=key[i]
        if(k in winner) print k > keep
        print trial,k,prior[k],incidence[k],info[k],solo[k],(solo[k]>=eps),(k in winner) >> details
    }
    close(keep)
    print trial,bound,mandatory,n,compulsory+0,best,mandatory+best,eps,loss
}
