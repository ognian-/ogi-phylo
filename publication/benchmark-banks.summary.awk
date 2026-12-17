# Recompute the portfolio score and charge independently for each policy.
# Raw proof values and advisory discovery statistics stay separate.
BEGIN {
    FS=OFS="\t"; OFMT="%.0f"
    starter[1]="classic"; starter[2]="early"; starter[3]="challenger"
    final[1]="independent"; final[2]="exchange"; final[3]="baseline"
    with_old=baseline!="-"
}
function bad(s) {print "invalid portfolio: " s >"/dev/stderr"; fail=1; exit 1}
FNR==1 {next}
FILENAME==ARGV[1] {
    if (known[$1]++) bad("duplicate case")
    order[++n]=$1; score[$1]=$2; target[$1]=$3; prior[$1]=$4; source[$1]=$5
    next
}
FILENAME==ARGV[2] {
    c=$1
    if (!known[c] || picked[c]++ || $2==$3 || $2!~/^(classic|early|challenger)$/ ||
        $3!~/^(classic|early|challenger)$/)bad("invalid selected arms")
    recipient[c]=$2; donor[c]=$3; retained[c]=$4; best[c]=$5
    parent_sha[c]=$15; donor_sha[c]=$16
    next
}
{
    c=$1; a=$2; k=c SUBSEP a
    if (NF!=37 || !known[c] || trials[k]++ || $28!=source[c]) bad("wrong trial or input " c " " a)
    status[k]=$37
    if (a!~/^(classic|early|challenger|independent|exchange)$/ && !(with_old && (a=="old"||a=="baseline")))
        bad("unexpected trial " a)
    if ($34=="failed" || $34=="rejected" || $5>$6 || $6!=score[c])bad("unchecked score " c " " a)
    l[k]=$5; owner[k]=$23; state[k]=$26
    if (a=="independent" || a=="exchange" || a=="baseline") {
        p=a=="baseline"?"old":recipient[c]
        d=a=="exchange"?donor[c]:"-"
        if ($3!=p || $4!=d || $24!=owner[c,p] || $27!=state[c,p] || $5<l[c,p] ||
            $25!=(a=="exchange"?owner[c,d]:"-")) bad("wrong continuation " c " " a)
    } else if ($3!="-" || $4!="-" || $24!="-" || $25!="-" || $27!="-") bad("opening with hints")
    for(j=12;j<=22;j++) {
        if ((j<=18 && $j!~/^[0-9]+$/) || (j>=19 && $j!~/^[0-9]+([.][0-9]+)?$/))bad("invalid charge")
        charge[k,j]=$j
        if(a~/^(classic|early|challenger)$/) portfolio[c,j]+=$j
        if(a!="old" && a!="baseline") experiment[c,j]+=$j
    }
    for(j=29;j<=33;j++) {
        if(a=="exchange" && $j!~/^[0-9]+$/)bad("missing donor telemetry")
        dc[k,j]=$j
    }
}
function sec(x){return sprintf("%.3f",x)}
function peak(x,y){return x>y?x:y}
END {
    if(fail || !n)exit 1
    print "case","arm","parent","donor","opening_lower","resumed_lower","retained_lower","proof_owner",\
          "upper","gap","gain","vs_r6","vs_history","work_cap","work","internal_verify_work","replay_work",\
          "peak_bytes","produce_s","produce_cpu_s","replay_s","replay_cpu_s","continuation_work",\
          "donor_work","donor_supports","donor_proposed","donor_violated","donor_added","proof_sha256"
    print "case","recipient","donor","opening_lower","independent","exchange","exchange_minus_independent",\
          "old","r6_lower","historical_lower","best_checked","best_owner","best_vs_r6","best_vs_history",\
          "donor_work","donor_supports","donor_proposed","donor_violated","donor_added",\
          "independent_work","exchange_work","old_work","all_candidate_work","best_proof_sha256","donor_status" > comparison
    for(i=1;i<=n;++i) {
        c=order[i]; max_lb=-1; mp=0
        for(j=1;j<=3;j++) {
            a=starter[j]; k=c SUBSEP a
            if(!trials[k])bad("missing opening")
            mp=peak(mp,peak(charge[k,17],charge[k,18]))
            if(l[k]>max_lb){max_lb=l[k]; first=a}
        }
        if(!picked[c] || max_lb!=best[c] || first!=retained[c] || max_lb!=l[c,recipient[c]] ||
           parent_sha[c]!=owner[c,recipient[c]] || donor_sha[c]!=owner[c,donor[c]]) bad("wrong selection")
        overall=first
        for(j=1;j<=2+with_old;j++) {
            a=final[j]; k=c SUBSEP a; old=a=="baseline"
            p=old?"old":recipient[c]; b=c SUBSEP p; d=a=="exchange"?donor[c]:"-"
            if(!trials[k] || !trials[b])bad("missing continuation")
            o=old?"old":first
            if(l[k]>l[c,o])o=a
            if(!old && l[k]>l[c,overall])overall=a
            for(f=12;f<=22;f++)cost[f]=charge[k,f]+(old?charge[b,f]:portfolio[c,f])
            cap=work*(old?1:3)+resume
            if(cost[12]>cap)bad("work exceeded")
            actual[k]=cost[12]
            pk=peak(peak(charge[k,17],charge[k,18]),old?peak(charge[b,17],charge[b,18]):mp)
            print c,a,p,d,l[b],l[k],l[c,o],o,score[c],score[c]-l[c,o],l[c,o]-l[b],\
                  l[c,o]-prior[c],l[c,o]-target[c],cap,cost[12],cost[15],cost[16],pk,\
                  sec(cost[19]),sec(cost[20]),sec(cost[21]),sec(cost[22]),charge[k,12],\
                  dc[k,29],dc[k,30],dc[k,31],dc[k,32],dc[k,33],owner[c,o]
        }
        x=c SUBSEP "exchange"; y=c SUBSEP "independent"; z=c SUBSEP "baseline"
        print c,recipient[c],donor[c],best[c],l[y],l[x],l[x]-l[y],(with_old?l[z]:"-"),\
              prior[c],target[c],l[c,overall],overall,l[c,overall]-prior[c],l[c,overall]-target[c],\
              dc[x,29],dc[x,30],dc[x,31],dc[x,32],dc[x,33],actual[y],actual[x],(with_old?actual[z]:"-"),\
              experiment[c,12],owner[c,overall],status[x] > comparison
    }
}
