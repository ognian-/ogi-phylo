# Compare all physically admitted first-round panels with historical
# direct support. This also works for a captured frame of a capped run.
BEGIN { OFS="\t" }
NR==FNR && $1=="R" && $2==1 && $5==4 {
    split($11,z,",")
    n=split($9,c,",")
    if (n<2 || n>4) next
    labels=terms=bare=""
    for (i=1;i<=$6;i++) {
        split(z[i],v,":")
        labels=labels (i>1?",":"") v[2]
    }
    for (i=1;i<=n;i++) {
        split(z[$6+i],v,":")
        terms=terms (i>1?",":"") z[$6+i]
        bare=bare (i>1?",":"") v[1]
        seen[n,v[1]]=1
        for (j=1;j<i;j++) {
            split(z[$6+j],u,":")
            edges[n,u[1],v[1]]=1
        }
    }
    exact[labels,terms]=weighted[terms]=sites[bare]=1
    added[n]++
    width[$4]=n
}
NR==FNR && $1=="M" && $2==1 && ($4 in width) {paid[width[$4]]++}
NR!=FNR && $1=="d1" && $3==1 {
    n=split($5,z,",")
    if (n<2 || n>4) exit 1
    ++total[n]
    hit[n]+=exact[$4,$5]
    same[n]+=weighted[$5]
    represented=links=0
    bare=""
    for (i=1;i<=n;i++) {
        split(z[i],v,":")
        bare=bare (i>1?",":"") v[1]
        represented+=seen[n,v[1]]
        for (j=1;j<i;j++) {
            split(z[j],u,":")
            links+=edges[n,u[1],v[1]]
        }
    }
    set[n]+=sites[bare]
    all[n]+=represented==n
    pair[n]+=links>0
    wedge[n]+=links>1 && n==3
}
END {
    if (total[2]!=295 || total[3]!=143 || total[4]!=19) exit 1
    print "arm","width","added","paid","historical","all_sites","any_pair","wedge","site_set","weighted","exact"
    for (n=2;n<=4;n++)
        print arm,n,added[n]+0,paid[n]+0,total[n],all[n]+0,pair[n]+0,wedge[n]+0,set[n]+0,same[n]+0,hit[n]+0
}
