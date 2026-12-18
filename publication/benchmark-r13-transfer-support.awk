# Post-replay audit. Compare the nine directly paid R12 donor recipes with one
# already verified v5 packing from the same d4 transfer. Use the same label
# multiset convention as R12's audit, including first-tip and factor values.
# awk [-v signature=FILE] -f benchmark-r13-transfer-support.awk d4audit.tsv d4payments.tsv proof.txt
function fail(why) { print "support audit: " why > "/dev/stderr"; failed=1; exit 1 }
function key(kind,idx,text,   a,n,i,j,x,s) {
    n=split(text,a,",")
    for (i=2;i<=n;++i) {
        x=a[i]
        for (j=i;j>1 && a[j-1]>x;--j) a[j]=a[j-1]
        a[j]=x
    }
    s=kind ":" idx
    for (i=1;i<=n;++i) s=s "," a[i]
    return s
}
BEGIN {
    if (ARGC!=4) fail("expected d4audit.tsv d4payments.tsv proof.txt")
    OFS="\t"
}
FILENAME==ARGV[1] {
    if (FNR==1) next
    id[++n]=$1; kind[$1]=$2; target[$1]=$6; donor[$1]=$8
    next
}
FILENAME==ARGV[2] {
    if (FNR==1 || !($2 in kind)) next
    k=key($5,$8,$9)
    if ($5!=kind[$2] || (k in old) || seen[$2]++) fail("inconsistent R12 payment")
    old[k]=$2
    next
}
$1=="topology_certify_hybrid" {
    field["terms"]=""
    for (j=3;j<=NF;++j) { split($j,p,"="); field[p[1]]=p[2] }
    h=field["kind"]
    # Optional payment signature for comparing two receipts with identical
    # premises. Expand rounded-cut ordinals into their primitive keys.
    # Only incidence labels are permuted here. Keep shape sequences intact.
    if (h=="g") {
        s="g:" field["index"]
        m=split(field["terms"],terms,",")
        for (j=1;j<=m;++j) {
            split(terms[j],p,":")
            if (!(p[1] in prim)) fail("unresolved ingredient")
            if (field["n"]+0>0 && (p[1] in mapped)) ++cuts[mapped[p[1]]]
            x="[" prim[p[1]] "*" p[2] "]"
            for (l=j;l>1 && z[l-1]>x;--l) z[l]=z[l-1]
            z[l]=x
        }
        for (j=1;j<=m;++j) s=s z[j]
    } else {
        if (h !~ /^[wbmq]$/) fail("unexpected d4 primitive")
        s=h=="m" ? key(h,field["index"],field["terms"]) : h ":" field["index"] ":" field["terms"]
        prim[field["ordinal"]]=s
    }
    if (signature!="" && field["n"]+0>0) print s,field["n"] "/" field["d"] > signature
    if (h!="m" && h!="q") next
    k=key(h,field["index"],field["terms"])
    if (!(k in old)) next
    r=old[k]
    mapped[field["ordinal"]]=r
    if (field["n"]+0>0) {
        ++paid[r]
        mass[r]=mass[r] (paid[r]>1 ? "," : "") field["n"] "/" field["d"]
    }
}
END {
    if (failed) exit 1
    if (n!=9) fail("expected all nine R12 imports")
    print "r12_row","kind","in_target","donor_payment","direct_copies","direct_masses","paid_cut_uses"
    for (i=1;i<=n;++i) {
        r=id[i]
        if (!seen[r]) fail("missing R12 recipe")
        print r,kind[r],target[r],donor[r],paid[r]+0,(paid[r]?mass[r]:"-"),cuts[r]+0
    }
}
