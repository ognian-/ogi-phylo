# BANK1 = F0 catalogue plus every unique new incidence in calls one to four.
# No input from later rounds or target identities.
function fail() {print "Invalid row",FILENAME,FNR > "/dev/stderr"; bad=1; exit 1}
ARGIND==1 {
    if ($1=="R"&&$5==3) {
        if ($2!=-1 || $7!=$6 || $8!=1) fail()
        seen[$6 ";" $11]=1
        m=split($9,v,",")
        if (m!=split($11,k,",")) fail()
        for(i=1;i<=m;i++) {
            split(v[i],cell,":")
            if(cell[2]!=1 || (k[i] in col && col[k[i]]!=cell[1])) fail()
            col[k[i]]=cell[1]
        }
    }
    if ($1=="F"&&$2>0) fail()
    next
}
ARGIND==2 {
    if (!(($1=="opening" || $1=="carry") && $2<4)) next
    arm[$2]++
    if (seen[$4 ";" $5]++) next
    count=split($5,labels,",")
    p="P 3 " $4 " " count
    r="R " $4 " 1 " count
    last=0
    for (i=1;i<=count;++i) {
        split(labels[i],x,":")
        if (!(labels[i] in col)) fail()
        c=col[labels[i]]+0
        if (c<=last) fail()
        last=c
        r=r " " c " 1"
        p=p " " x[1] " " x[2]
    }
    R[++n]=r
    P[n]=p
    next
}
FNR==1 {
    if ($1!="BANK1" || $5!=48722 || $6!=3859 || !n || length(arm)!=4) fail()
    np=$5; nc=$6
    $5+=n
}
$1=="R"&&++nr==np+1 { for (i=1;i<=n;++i) print R[i] }
$1=="K"&&++nk==1 { for (i=1;i<=n;++i) print P[i] }
{print}
END {if (bad||nr!=np+nc||nk!=nc||!n) exit 1}
