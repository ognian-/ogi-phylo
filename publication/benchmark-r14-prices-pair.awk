# A witness of indispensability restricted to the two new d4 payees, at
# step 12. Replay with prices/tail/covers.tsv then d4-tail/HISTORY.tsv.
# Increase occurrence 5930 by the incidence deficit. Increase site 917
# to protect its bridge p2512. Recheck all old rows after both edits.
BEGIN {
    FS=OFS="\t"
    d=100000000000
    inc="p46669"
    shape="p46698"
    delta=1167315174
    OFMT=CONVFMT="%.0f"
    if(complements!="")print "row","family","deficit_n","d" > complements
}
function fail(msg){print msg > "/dev/stderr"; invalid=1; exit 1}
# All calculations use integers strictly below 2^52 on binary64 awk.
function exact(x){
    if(x<=-4503599627370496 || x>=4503599627370496 || int(x)!=x)fail("integer extent")
    return x
}
NR==FNR{
    if($1=="d4" && $2==11){
        if($3!=count+0 || $5!=d || $4<0)fail("missing prices")
        x[count+0]=exact($4+0)
        ++count
    }
    next
}
$1=="H"{
    sites=$6
    origin=exact($8*d)
    for(j=0;j<sites;++j)origin=exact(origin+x[j])
    if(origin!=1104602379527228 || sites!=3221)fail("unexpected old cover")
    x[5930]=exact(x[5930]+delta)
    x[917]=exact(x[917]+delta)
    cap=exact(origin+delta)
}
$1=="P" && $4!=count {fail("column count")}
$1=="R"{
    alternative=0
    if($2==2){
        if($5!=3 && $5!=4)fail("unexpected new cut")
        added[$4]=1
        if($4==shape){++s;next}
        if($4==inc)++i
        else {alternative=1; ++all[$5]}
    }else ++old
    total=exact(-$7*d)
    n=split($9,c,",")
    for(k=1;k<=n;++k){
        if(split(c[k],t,":")!=2 || !(t[1] in x))fail("unknown column")
        total=exact(total+exact(x[t[1]]*t[2]))
    }
    if(alternative){
        if(total<0){
            ++violated[$5]
            if(complements!="")printf "%s\t%s\t%.0f\t%.0f\n",$4,($5==3?"incidence":"shape"),-total,d > complements
        }
    }else if(total<0 || ($4==inc && total!=0))fail("cover fails at " $4)
}
$1=="F" && $2==2{
    if($9!=100000000)fail("packing scale")
    charge=exact($8*1000)
}
$1=="M" && $2==2 && $4 in added{
    if($5<=0 || ($4!=inc && $4!=shape))fail("third paid addition")
    ++paid[$4]
}
END{
    if(invalid || old!=50435 || s!=1 || i!=1 || all[3]+all[4]!=846 || paid[inc]!=1 || paid[shape]!=1 || charge<=cap)exit 1
    print "old_rows","incidence","shape","d","old_cap_n","edit_n","incidence_only_cap_n","pair_n","min_shape_gain_n", \
          "other_incidence","violating_incidence","other_shapes","violating_shapes"
    printf "%d\t%s\t%s\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%d\t%d\t%d\t%d\n", \
           old,inc,shape,d,origin,delta,cap,charge,charge-cap,all[3],violated[3],all[4],violated[4]
}
