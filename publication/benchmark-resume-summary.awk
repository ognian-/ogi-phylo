# Report every chain separately, then combine only identities checked against
# the same pinned founder. Costs of all requested chains survive the merge.
BEGIN {
    FS=OFS="\t"; OFMT="%.0f"
    print "chain","case","passes","lower","upper","upper_UA","lower_owner","upper_owner",\
          "latest_state","proof_work","internal_verify_work","certificate_replay_work",\
          "produce_s","produce_cpu_s","replay_s","replay_cpu_s","audit_s","audit_cpu_s",\
          "peak_bytes","replay_peak_bytes","lower_sha256","upper_sha256" > results
}
function bad(why){ print "invalid continuation: " why >"/dev/stderr"; failed=1; exit 1 }
FNR==1 { next }
FILENAME==ARGV[1] {
    k=$1; c=$4
    if (k in label) bad("duplicate chain")
    if (!needed[c]++) { order[++n]=c; target_l[c]=$7; target_u[c]=$8; founder[c]=$5 }
    if (target_l[c]!=$7 || target_u[c]!=$8 || founder[c]!=$5) bad("inconsistent plan")
    label[k]=c; keys[++m]=k
    next
}
{
    k=$1; c=$3
    if (NF!=28 || !(k in label) || label[k]!=c || $2!=seen[k]++ || $2>passes) bad("unexpected stage")
    if ($4!~/^[0-9]+$/ || $5!~/^[0-9]+$/ || $4>$5 || $4>target_u[c] || $5<target_l[c]) bad("incompatible interval")
    if ($2 && ($11!=sha[k] || $4<l[k] || $5>u[k] || l[k]==u[k])) bad("lost or extra continuation")
    if ($2 && (($4==l[k] && ($7!=lo[k] || $27!=lp[k])) || ($5==u[k] && ($8!=hi[k] || $28!=up[k])))) bad("lost tie owner")
    for(j=15;j<=26;j++) {
        if (!$2 && (j==17 || j==19) && $j=="-") continue
        if ((j<=20 && $j!~/^[0-9]+$/) || (j>20 && $j!~/^[0-9]+([.][0-9]+)?$/)) bad("invalid cost")
        if (j==18 || j==19) { if ($j>sum[k,j]) sum[k,j]=$j; continue }
        sum[k,j]+=$j; total[c,j]+=$j
        if (j<=17 && total[c,j]>9007199254740991) bad("cumulative work exceeds exact range")
    }
    l[k]=$4; u[k]=$5; ua[k]=$6; lo[k]=$7; hi[k]=$8; latest[k]=$9; sha[k]=$10; lp[k]=$27; up[k]=$28
}
function secs(x){return sprintf("%.3f",x)}
END {
    if (failed) exit 1
    if (!n) bad("empty plan")
    for (i=1;i<=m;i++) {
        k=keys[i]; c=label[k]
        if (!seen[k] || (seen[k]!=passes+1 && l[k]!=u[k])) bad("incomplete chain " k)
        print k,c,seen[k]-1,l[k],u[k],ua[k],lo[k],hi[k],latest[k],sum[k,15],sum[k,16],0+sum[k,17],\
              secs(sum[k,21]),secs(sum[k,22]),secs(sum[k,23]),secs(sum[k,24]),secs(sum[k,25]),secs(sum[k,26]),\
              sum[k,18],sum[k,19]+0,lp[k],up[k] > results
        if (!(c in best_l) || l[k]>l[best_l[c]]) best_l[c]=k
        if (!(c in best_u) || u[k]<u[best_u[c]]) best_u[c]=k
        rounds[c]+=seen[k]-1
    }
    print "case","chains","passes","lower","upper","gap","target_lower","target_upper","lower_vs_target","upper_vs_target",\
          "lower_chain","upper_chain","lower_owner","upper_owner","upper_UA","proof_work","internal_verify_work",\
          "certificate_replay_work","wall_s_sum","cpu_s_sum","gate"
    for (i=1;i<=n;++i) {
        c=order[i]; a=best_l[c]; b=best_u[c]
        if (l[a]>u[b]) bad("cross-chain contradiction")
        meet_l=l[a]>=target_l[c]; meet_u=u[b]<=target_u[c]
        gate=meet_l?(meet_u?"BOTH":"LOWER"):(meet_u?"TREE":"NEITHER")
        print c,needed[c],rounds[c],l[a],u[b],u[b]-l[a],target_l[c],target_u[c],l[a]-target_l[c],u[b]-target_u[c],\
              a,b,lo[a],hi[b],ua[b],total[c,15],total[c,16],0+total[c,17],\
              secs(total[c,21]+total[c,23]+total[c,25]),secs(total[c,22]+total[c,24]+total[c,26]),"CONTINUED_" gate
        if (gate!="BOTH") miss=1
    }
    if (strict && miss) exit 1
}
