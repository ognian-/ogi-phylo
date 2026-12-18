# Extract the frozen compact-new checkpoint payments and all dependencies.
# Rebuild the same menu twice, allowing only proposed direct-chart upgrades.
FILENAME==ARGV[1] {
    if (FNR>1 && $3 && $9>$4 && $9>$7 && $9>$8) chart[$1]=$9
    next
}
FILENAME==ARGV[2] {
    if ($1 in chart) {
        key=""
        for (i=6;i<=NF;i++) key=key " " $i
        raised[key]=chart[$1]
    }
    next
}
$1=="H" { rows=$4; nw=$5; next }
$1=="R" {
    j=$2
    p=6+2*$5
    k=kind[j]=$p
    debit[j]=$(p+1)
    n[j]=$(p+2)
    key=""
    for (i=0;i<n[j];i++) {
        a[j,i]=$(p+3+2*i)
        b[j,i]=$(p+4+2*i)
        if (k>=5 && k<=7) key=key " " a[j,i]
    }
    if (key in raised) proposed[j]=raised[key]
    next
}
$1=="M" { keep[$2]=1; pay[$2]=$3 " " $4; next }
function cite(j,i) {
    if (i<0 || i>=j) exit 2
    keep[i]=1
}
function operand(id) { return id<nw ? id : nw+dest[id-nw] }
END {
    for (j=rows-1;j>=0;j--) if (keep[j]) {
        for (i=0;i<n[j];i++) {
            if (kind[j]==14) cite(j,a[j,i])
            if (kind[j]==8 || kind[j]==9) {
                if (a[j,i]>=nw) cite(j,a[j,i]-nw)
                if (b[j,i]>=nw) cite(j,b[j,i]-nw)
            }
        }
    }
    for (j=0;j<rows;j++) if (keep[j]) {
        dest[j]=count++
        if (j in proposed) changes++
    }
    if (length(pay)!=164 || changes!=2) exit 2
    print count,length(pay)
    for (j=0;j<rows;j++) if (keep[j]) {
        k=kind[j]
        printf "%d %d %d %d",k,debit[j],n[j],proposed[j]+0
        for (i=0;i<n[j];i++) {
            x=a[j,i]
            y=b[j,i]
            if (k==14) x=dest[x]
            if (k==8 || k==9) {
                x=operand(x)
                y=operand(y)
            }
            printf " %d %d",x,y
        }
        print ""
    }
    for (j=0;j<rows;j++) if (j in pay) print dest[j],pay[j]
}
