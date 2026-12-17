# Always charge the entire shared prefix to every final policy. Counterfactual
# comparisons never borrow a certificate or a fractional score from a sibling.
BEGIN {
    FS=OFS="\t"; OFMT="%.0f"
    starter[1]="classic"; starter[2]="early"; starter[3]="challenger"
    ns=split(states,mode,","); nb=split(batches,batch,",")
    control_on=(control!="none"); total=3*(work+probe)+resume
    for(i=1;i<=3;i++) {
        s=starter[i]
        if(probe)allowed["probe-" s]="probe"
        allowed[s]="opening"
    }
    for(i=1;i<=nb;i++)for(j=1;j<=ns;j++) {
        s=mode[j] "-" batch[i]
        offer[s]=mode[j]; request[s]=batch[i]; allowed[s]="final"; final[++nf]=s
    }
    if(control_on)allowed["baseline"]="final"
}
function fail(s){print "invalid adaptive portfolio: " s > "/dev/stderr"; failed=1; exit 1}
function max(x,y){return x>y?x:y}
function sec(x){return sprintf("%.3f",x)}
function difference(c,a,b) { return trials[c,b]?lb[c,a]-lb[c,b]:"-" }
FNR==1 { next }
FILENAME==ARGV[1] {
    if(known[$1]++)fail("duplicate case")
    order[++n]=$1; score[$1]=$2; target[$1]=$3; prior[$1]=$4; source[$1]=$5
    next
}
FILENAME==ARGV[2] {
    c=$1
    if(!known[c] || picked[c]++ || $2==$3)fail("bad selection")
    recipient[c]=$2; donor[c]=$3; owner[c]=$4; best[c]=$5
    parent_sha[c]=$15; donor_sha[c]=$16
    next
}
{
    c=$1; a=$2; k=c SUBSEP a; phase=$38; final_arm=(phase=="final")
    if(NF!=50 || !known[c] || trials[k]++ || $28!=source[c] || allowed[a]!=phase ||
       $34=="failed" || $34=="rejected" || $5>$6 || $6!=score[c])fail("invalid trial " c " " a)
    lb[k]=$5; proof[k]=$23; state[k]=$26; restored[k]=$35
    if(phase=="opening" || a=="baseline") {
        if($3!="-" || $4!="-" || $24!="-" || $25!="-" || $27!="-")fail("opening with hints")
        cap=(a=="baseline"?base:work)
    } else {
        p=recipient[c]; mode1=offer[a]; b=request[a]; cap=resume
        if(phase=="probe"){p=substr(a,7); mode1="full"; b="none"; cap=probe}
        d=b=="none"?"-":donor[c]
        if(!trials[c,p] || $3!=p || $4!=d || $8!=lb[c,p] || $5<lb[c,p] || $24!=proof[c,p] ||
           $25!=(d=="-"?"-":proof[c,d]) || $27!=(mode1=="full"?state[c,p]:"-") ||
           $39!=mode1 || $40!=b)fail("wrong continuation " c " " a)
    }
    if($41!=cap || $12>cap)fail("stage cap exceeded")
    for(j=12;j<=22;j++) {
        if((j<=18 && $j!~/^[0-9]+$/) || (j>=19 && $j!~/^[0-9]+([.][0-9]+)?$/))fail("invalid charge")
        charge[k,j]=$j
        if(!final_arm) shared[c,j]+=$j
    }
    peak[k]=max($17,$18)
    if(!final_arm) mp[c]=max(mp[c],peak[k])
    if(a!="baseline")experiment[c]+=$12
    if($42!="R7") executed[c]+=$12
    for(j=29;j<=33;j++)don[k,j]=$j
    for(j=43;j<=50;j++)don[k,j]=$j
    status[k]=$37
}
END {
    if(failed || !n)exit 1
    print "case","arm","parent","donor","opening_best","resumed_lower","retained_lower","proof_owner",\
        "upper","gap","gain","vs_r6","vs_history","work_cap","work","internal_verify_work","replay_work",\
        "peak_bytes","produce_s","produce_cpu_s","replay_s","replay_cpu_s","continuation_work",\
        "restored","vs_none","vs_proof","vs_baseline","donor_status","donor_work","donor_supports",\
        "donor_proposed","donor_violated","donor_added","donor_batch","donor_batches","donor_refits",\
        "donor_paid","donor_refit_work","donor_first_work","donor_first_lower","donor_last_lower","proof_sha256"
    printf "case\trecipient\tdonor\topening_best" > comparison
    for(i=1;i<=nf;i++)printf "\t%s",final[i] > comparison
    print "","baseline","baseline_cap","policy_cap","r6_lower","historical_lower","best_candidate","best_owner",\
        "best_vs_r6","best_vs_history","prefix_work","all_candidate_work","new_work_incl_baseline","best_proof_sha256" > comparison
    for(i=1;i<=n;++i) {
        c=order[i]; p=recipient[c]; d=donor[c]; o=owner[c]; strongest=o
        for(a in allowed) if(!trials[c,a])fail("missing " a)
        for(a in allowed) if(allowed[a]!="final" && lb[c,a]>best[c])fail("skipped stronger proof")
        if(!picked[c] || best[c]!=lb[c,o] || best[c]!=lb[c,p] || parent_sha[c]!=proof[c,p] ||
           donor_sha[c]!=proof[c,d] || allowed[p]!=(probe?"probe":"opening") || allowed[p]!=allowed[d])
            fail("wrong selection")
        printf "%s\t%s\t%s\t%s",c,p,d,best[c] > comparison
        for(j=1;j<=nf+control_on;++j) {
            baseline=j>nf
            a=baseline?"baseline":final[j]; k=c SUBSEP a
            for(f=12;f<=22;f++)cost[f]=charge[k,f]+(baseline?0:shared[c,f])
            if(!baseline) {
                if(cost[12]>total)fail("portfolio cap exceeded")
                if(lb[k]>lb[c,strongest])strongest=a
                printf "\t%s",lb[k] > comparison
            }
            keep=(baseline || lb[k]>best[c])?a:o
            b=baseline?"none":request[a]
            print c,a,(baseline?"-":p),(b=="none"?"-":d),(baseline?"-":best[c]),lb[k],lb[c,keep],keep,\
                score[c],score[c]-lb[c,keep],(baseline?"-":lb[k]-best[c]),lb[c,keep]-prior[c],lb[c,keep]-target[c],\
                (baseline?base:total),cost[12],cost[15],cost[16],max(peak[k],baseline?0:mp[c]),\
                sec(cost[19]),sec(cost[20]),sec(cost[21]),sec(cost[22]),(baseline?"-":charge[k,12]),restored[k],\
                (baseline?"-":difference(c,a,offer[a] "-none")),(baseline?"-":difference(c,a,"proof-" b)),\
                difference(c,a,"baseline"),status[k],don[k,29],don[k,30],don[k,31],don[k,32],don[k,33],\
                don[k,43],don[k,44],don[k,45],don[k,46],don[k,47],don[k,48],don[k,49],don[k,50],proof[c,keep]
        }
        print "",(control_on?lb[c,"baseline"]:"-"),base,total,prior[c],target[c],lb[c,strongest],strongest,\
            lb[c,strongest]-prior[c],lb[c,strongest]-target[c],shared[c,12],experiment[c],executed[c],proof[c,strongest] > comparison
    }
}
