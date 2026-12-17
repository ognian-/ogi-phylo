# Aggregate candidate and matched control independently. Only the original
# tree identity and numeric targets are shared across proof searches.
BEGIN { FS=OFS="\t"; OFMT="%.0f" }
function bad(reason) { print "invalid fixed-tree comparison: " reason >"/dev/stderr"; fail=1; exit 1 }
function sec(a) { return sprintf("%.3f",a) }
FNR==1 { next }
FILENAME==ARGV[1] {
    if (have[$1]++) bad("duplicate case")
    hl[$1]=$2; hu[$1]=$3; rl[$1]=$4; ru[$1]=$5; founder[$1]=$10; tree[$1]=$11
    order[++n]=$1
    next
}
{
    c=$1; s=$2; a=$3
    k=c SUBSEP s SUBSEP a
    if (NF!=31 || !have[c] || (s!="tree" && s!="founder") || (s!=sources && sources!="both") ||
        (a!="candidate" && (a!="baseline" || arms!=2))) bad("unplanned stage")
    if ($4!=count[k]++ || $4>passes || $26!=(s=="tree"?tree[c]:founder[c])) bad("wrong pass or source")
    if ($4 && (low[k]==high[k] || $5<low[k] || $6>high[k] || $28!=sha[k] || $30!=state[k])) bad("broken chain")
    if (!$4 && ($28!="-" || $30!="-")) bad("unexpected prior")
    if ($5>$6 || $6-$5!=$8 || $5-rl[c]!=$10 || $5-hl[c]!=$11 || $6-ru[c]!=$12 || $6-hu[c]!=$13)
        bad("wrong endpoint")
    if (!$4) first[k]=$5
    if (!$4 || $5>low[k]) { owner[k]=$31; winning[k]=$27 }
    low[k]=$5; high[k]=$6; sha[k]=$27; state[k]=$29; latest[k]=$31
    for (j=14;j<=25;j++) {
        if ((j<=21 && $j!~/^[0-9]+$/) || (j>21 && $j!~/^[0-9]+([.][0-9]+)?$/)) bad("invalid cost")
        if (j==19 || j==20) { if ($j>cost[k,j]) cost[k,j]=$j; continue }
        cost[k,j]+=$j
        if (j<=18 && cost[k,j]>9007199254740991) bad("work precision")
    }
}
END {
    if (fail || !n) exit 1
    print "case","source","arm","resumptions","initial_lower","best_lower","upper","gap","resume_gain",\
          "lower_vs_r5","lower_vs_history","upper_vs_r5","upper_vs_history","work","internal_verify_work",\
          "replay_work","peak_bytes","replay_peak_bytes","produce_s","produce_cpu_s","replay_s","replay_cpu_s",\
          "best_directory","latest_directory","best_proof_sha256"
    print "case","source","lower","r5_lower","historical_lower","lower_vs_r5","lower_vs_history",\
          "baseline_lower","lower_vs_baseline","upper","r5_upper","historical_upper","baseline_upper",\
          "work","baseline_work","initial_lower","resume_gain","best_directory" > comparison
    if (sources=="both") { modes[1]="tree"; modes[2]="founder"; ns=2 } else { modes[1]=sources; ns=1 }
    for (i=1;i<=n;i++) for (j=1;j<=ns;j++) {
        c=order[i]; s=modes[j]; prefix=c SUBSEP s SUBSEP
        for (b=1;b<=arms;b++) {
            a=b==1?"candidate":"baseline"; k=prefix a
            if (!count[k] || (count[k]!=passes+1 && low[k]!=high[k])) bad("incomplete chain " c " " s " " a)
            print c,s,a,count[k]-1,first[k],low[k],high[k],high[k]-low[k],low[k]-first[k],\
                  low[k]-rl[c],low[k]-hl[c],high[k]-ru[c],high[k]-hu[c],cost[k,14],cost[k,17],\
                  cost[k,18],cost[k,19],cost[k,20],sec(cost[k,22]),sec(cost[k,23]),sec(cost[k,24]),sec(cost[k,25]),\
                  owner[k],latest[k],winning[k]
        }
        k=prefix "candidate"; z=prefix "baseline"
        print c,s,low[k],rl[c],hl[c],low[k]-rl[c],low[k]-hl[c],(arms==2?low[z]:"-"),\
              (arms==2?low[k]-low[z]:"-"),high[k],ru[c],hu[c],(arms==2?high[z]:"-"),cost[k,14],\
              (arms==2?cost[z,14]:"-"),first[k],low[k]-first[k],owner[k] > comparison
    }
}
