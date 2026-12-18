# Read the scored arms, ranking and predictions tables in that order.
# Expected counts and mass are for k draws without replacement among
# exactly the dormant rows of the given arm. No independence assumption
# across arms or across related parents is needed for these expectations.
BEGIN {
    FS=OFS="\t"
    OFMT="%.12g"
    if (ARGC!=4) fail("supply arms.tsv ranking.tsv predictions.tsv")
    split("rate count mass",targets," ")
}
function fail(message) {
    print message > "/dev/stderr"
    error=1
    exit 2
}
function key(){return $1 SUBSEP $2 SUBSEP $3}
FNR==1 {
    if ($1!="name" || $2!="case") fail("unexpected table header")
    if (FILENAME==ARGV[1]) {
        for(i=1;i<=NF;i++) if($i=="dormant") slot=i
        if(!slot || $4!="arm") fail("missing arm or dormant count")
    } else if (FILENAME==ARGV[2]) {
        if ($4!="k" || $8!="direct_hits" || $11!="residual_mass") fail("missing ranking columns")
    } else if ($4!="model" || $5!="rate_prediction" || $10!="mass_actual") fail("missing predictions")
    next
}
FILENAME==ARGV[1] {
    k=$1 SUBSEP $2 SUBSEP $4
    if ((k in bank) || $slot !~ /^[0-9]+$/) fail("bad bank")
    bank[k]=$slot+0
    next
}
FILENAME==ARGV[2] {
    k=key()
    if (!(k in bank) || ranked[k]++ || $4>bank[k] || $6>bank[k] ||
        $8>$6 || $9>$6 || $8>$4 || $9>$4) fail("invalid ranking denominator")
    if (!bank[k]) next
    labels++
    activations+=$6
    payments+=$7
    expected_hits+=$4*$6/bank[k]
    expected_mass+=$4*$7/bank[k]
    direct+=$8
    residual+=$9
    direct_mass+=$10
    residual_mass+=$11
    next
}
{
    if (!(key() in bank)) fail("unmatched prediction")
    if ($4!="direct" && $4!="residual") next
    if(!($2 in groups)) groups[$2]=++size
    names[groups[$2]]=$2
    for(i=1;i<=3;i++) {
        col=3+2*i
        if ($col=="-" || $(col+1)=="-") continue
        d=$col-$(col+1)
        if (seen[key(),i,$4]++) fail("duplicate prediction")
        counts[$2,i,$4]++
        loss[$2,i,$4]+=d<0?-d:d
    }
}
END {
    if(error) exit 2
    print "target","slates","actual","uniform_expected","direct","residual"
    print "activations",labels+0,activations+0,expected_hits+0,direct+0,residual+0
    print "mass",labels+0,payments+0,expected_mass+0,direct_mass+0,residual_mass+0
    print "target","dataset","labels","direct_mae","residual_mae","residual_minus_direct"
    for(i=1;i<=3;i++) for(j=1;j<=size;j++) {
        g=names[j]
        n=counts[g,i,"direct"]
        if(n!=counts[g,i,"residual"]) fail("different prediction coverage")
        if(!n) continue
        a=loss[g,i,"direct"]/n
        b=loss[g,i,"residual"]/n
        print targets[i],g,n,a,b,b-a
    }
}
