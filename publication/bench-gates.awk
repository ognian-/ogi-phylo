# Fold only replay rows into a historical interval. A fresh row must stand
# by itself. A replay bound must never upgrade a newly generated receipt.
BEGIN { FS=OFS="\t" }
FNR==1 { next }
FILENAME==ARGV[1] {
    if (planned[$1]++) fail=1
    k=$2 SUBSEP $3
    if (!needed[k]++) { order[++n]=k; kind[k]=$2; label[k]=$3 }
    if (!(k in lo) || $8>lo[k]) lo[k]=$8
    if (!(k in hi) || $9<hi[k]) hi[k]=$9
    next
}
{
    if (!($1 in planned) || seen[$1]++) fail=1
    k=$2 SUBSEP $3
    if (!(k in needed)) fail=1
    done[k]++
    if (!(k in lb) || $5>lb[k]) { lb[k]=$5; lowowner[k]=$1 }
    if (!(k in ub) || $6<ub[k]) { ub[k]=$6; highowner[k]=$1 }
}
END {
    print "kind","case","checked","expected","lower","upper","lower_vs_target","upper_vs_target","lower_trial","upper_trial","gate"
    for (i=1;i<=n;++i) {
        k=order[i]
        if (done[k]!=needed[k]) {
            print kind[k],label[k],0+done[k],needed[k],"-","-","-","-","-","-","INCOMPLETE"
            fail=1
            continue
        }
        status="REPLAY_MATCH"
        if (kind[k]=="warm") status="WARM_TREE_MATCH"
        if (kind[k]=="checkpoint") {
            if (lb[k]<lo[k] || ub[k]>hi[k]) {status="CHECKPOINT_LOST"; fail=1}
            else if (lb[k]>lo[k] || ub[k]<hi[k]) status="CHECKPOINT_IMPROVED"
            else status="CHECKPOINT_RETAINED"
        } else if (kind[k]=="fresh") {
            if (lb[k]>=lo[k] && ub[k]<=hi[k]) status="FRESH_BOTH"
            else if (ub[k]<=hi[k]) status="FRESH_TREE"
            else if (lb[k]>=lo[k]) status="FRESH_LOWER"
            else status="FRESH_NEITHER"
            if (strict && status!="FRESH_BOTH") fail=1
        } else if (kind[k]=="replay" && (lb[k]!=lo[k] || ub[k]!=hi[k])) {
            status="REPLAY_MISMATCH"
            fail=1
        }
        print kind[k],label[k],done[k],needed[k],lb[k],ub[k],lb[k]-lo[k],ub[k]-hi[k],lowowner[k],highowner[k],status
    }
    if (!n || fail) exit 1
}
