# Compare completed offers with original primitive identities. Never feed
# a later payment or admission back to the native producer.
BEGIN {OFS="\t"}
function blocks(labels,     n,c,v,i,last,key) {
    n=split(labels,c,",")
    for (i=1;i<=n;++i) {
        split(c[i],v,":")
        if (i==1 || v[1]!=last) key=key (i==1?"":",") v[1]
        last=v[1]
    }
    return key
}
NR==FNR {
    if ($1=="R" && $5==3) {
        k=$6 ";" $11
        if ($2<0) original[k]=1
        else {
            born[$4]=$2
            key[$4]=k
            eligible[k]=$2
            group[$4]=blocks($11)
            if ($2==1) ordered[++f1]=k
        }
    }
    if ($1=="M" && $2==4 && ($4 in born)) {
        target[++N]=$4
        paid[key[$4]]=$4
    }
    next
}
FNR==1 {next}
{
    a=$1 SUBSEP $2
    if (!(a in names)) { names[a]=$1; offsets[a]=$2; order[++arms]=a }
    k=$4 ";" $5
    if (original[k] || seen[a,k]++) next
    n[a]++
    if (a=="opening" SUBSEP 0 && k!=ordered[n[a]]) bad=1
    if (eligible[k]) hits[a,eligible[k]]++
    if (paid[k]) winner[a,paid[k]]=1
    present[a,blocks($5)]=1
}
END {
    if (N!=21 || f1!=4 || bad || n["opening" SUBSEP 0]!=f1) {
        print "opening replay or target cohort mismatch",N,f1,bad,n["opening" SUBSEP 0] > "/dev/stderr";exit 1
    }
    print "policy","offset","fresh_from_F0","F1","F2","F3","F4","paid_exact","paid_same_blocks"
    print "policy","offset","row","birth","blocks","exact","same_blocks" > detail
    for (i=1;i<=arms;++i) {
        a=order[i]
        exact=support=0
        for (j=1;j<=N;++j) {
            k=target[j]
            exact+=winner[a,k]
            support+=present[a,group[k]]
            print names[a],offsets[a],k,born[k],group[k],winner[a,k]+0,present[a,group[k]]+0 > detail
        }
        print names[a],offsets[a],n[a]+0,hits[a,1]+0,hits[a,2]+0,hits[a,3]+0,hits[a,4]+0,exact,support
    }
}
