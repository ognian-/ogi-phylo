# Exploratory only. Apply the last d4 batch retrospectively to earlier,
# independently checked covers. These rows were unavailable to prior forecasts.
BEGIN {FS=OFS="\t"}
function fail(msg){print msg >"/dev/stderr";bad=1;exit 1}
FILENAME==ARGV[1]{if(NR>1){p[$2]=$4;rank[$2]=$3}next}
FILENAME!=ARGV[6]{
    if(FNR==1){++count;next}
    x[count,$1,$2]=$3+0;next
}
$4 in p {
    if($5!=3||$8!=1)fail("expected incidence")
    n=split($9,c,",")
    for(j=1;j<=4;++j){
        for(k=0;k<17;++k){
            d=$7*1e11
            for(i=1;i<=n;++i){
                split(c[i],z,":")
                if(z[2]!=1||!((j,0,z[1]) in x))fail("unknown coordinate")
                d-=((j,k,z[1]) in x)?x[j,k,z[1]]:x[j,0,z[1]]
                if(d>4e15||d< -4e15)fail("price range")
            }
            if(k==0)a=d
            if(k==0||d<lo)lo=d
            if(k==0||d>hi)hi=d
        }
        if(j==4&&a!=p[$4])fail("changed final margin")
        printf "%d\t%s\t%d\t%.0f\t%.0f\t%.0f\n",j-1,$4,rank[$4],a,lo,hi
    }
    ++paid
}
END{if(bad||count!=4||paid!=21)exit 1}
