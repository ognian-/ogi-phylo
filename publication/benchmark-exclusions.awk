# Summarize calls, keeping checkpoint gauges separate from call totals.
function bad(why) { failed=1; print "exclusions: " why >"/dev/stderr"; exit 1 }
function val(k) { if (!(k in col)) bad("missing " k); return $(col[k]) }
BEGIN {
    FS=OFS="\t"
    n=split(arms,order,",")
    m=split("work verify_work replay_work elapsed_ns " totals,metrics," ")
}
NR==1 {
    for(i=1;i<=NF;i++) col[$i]=i
    width=NF
    next
}
{
    if (NF!=width) bad("wrong field count")
    a=val("arm")
    if (++calls[a]!=val("pass")) bad("wrong pass number")
    limit[a]+=val("work_cap")
    verify_limit[a]+=val("verify_cap")
    repeated[a]+=(val("repeated")=="true")
    timeouts[a]+=(val("branch_timeout")=="true")
    low[a]=val("lower")
    high[a]=val("upper")
    nodes[a]=val("checkpoint_nodes")
    leaves[a]=val("checkpoint_leaves")
    proof[a]=val("proof")
    if (val("peak_bytes")>peak[a]) peak[a]=val("peak_bytes")
    for (i=1;i<=m;i++) {
        x=val(metrics[i])
        if (x !~ /^[0-9]+$/) bad("invalid count " metrics[i])
        total[a,metrics[i]]+=x
    }
}
END {
    if (failed) exit 1
    printf "arm\tcalls\tlower\tupper\tvs_613\tvs_628\tcheckpoint_nodes\tcheckpoint_leaves\trepeats\ttimeouts\tpeak_bytes\tunused_work"
    for (i=1;i<=m;i++) printf "\t%s", metrics[i]
    print "\tproof"
    for (j=1;j<=n;j++) {
        a=order[j]
        expected=(a~/^short-/ ? parts : 1)
        if (!calls[a] || calls[a]>expected || limit[a]>work || verify_limit[a]>internal ||
            (low[a]!=high[a] && (limit[a]!=work || verify_limit[a]!=internal || calls[a]!=expected)))
            bad("incomplete or over cap " a)
        printf "%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%.0f\t%.0f", a,calls[a],low[a],high[a],
            low[a]-613,low[a]-628,nodes[a],leaves[a],repeated[a],timeouts[a],peak[a],work-total[a,"work"]
        for (i=1;i<=m;i++) printf "\t%.0f",total[a,metrics[i]]
        print "\t" proof[a]
    }
}
