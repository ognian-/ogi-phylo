# R13-only frozen fits. Compare the first two R14 steps inspected during
# the pilot with subsequent steps held aside for the exploratory policies.
BEGIN{FS=OFS="\t"}
NR==FNR {
    if($2!="r14")next
    group=$1 SUBSEP $3
    if($5==0){++segment[group];next}
    key=group SUBSEP ($4-1)
    if(key in label || !segment[group])exit 1
    label[key]=($3=="contacts"?"contacts":segment[group]==1?"base":"more")
    next
}
$1!="r13_only"||$11=="NA"{next}
{
    group=$4 SUBSEP $5 SUBSEP $6
    if(!(group in label))exit 1
    target=label[group] OFS $3 OFS $7
    arm=target SUBSEP $4 SUBSEP $5
    ds=target SUBSEP $4
    ds_for[arm]=ds
    output[ds]=target
    steps[arm]++
    total[target]++
    for(j=11;j<=17;++j)if($j!="NA"){sum[arm,j]+=$j; valid[target,j]=1}
}
END{
    for(a in steps){
        d=ds_for[a]
        arms[d]++
        for(j=11;j<=17;++j)arm_sum[d,j]+=sum[a,j]/steps[a]
    }
    for(d in arms){
        target=output[d]
        datasets[target]++
        for(j=11;j<=17;++j)macro[target,j]+=arm_sum[d,j]/arms[d]
    }
    for(target in datasets){
        printf "%s\t%d\t%d",target,datasets[target],total[target]
        for(j=11;j<=17;++j)if(valid[target,j])printf "\t%.9g",macro[target,j]/datasets[target]
        else printf "\tNA"
        print ""
    }
}
