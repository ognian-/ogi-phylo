# GNU awk. Compare completed stages at identical proof production budgets.
# Input in order: R17 target table, R16 repeat, R17 cold, R17 repeat stages.
# This is a trace readout, not a counterfactual run with a smaller limit.
BEGIN {
    FS=OFS="\t"
    CONVFMT=OFMT="%.17g"
    m=split("12 24 48 64 96 128 160 192 256 384 512 768 1024",limit," ")
    name[2]="R16-final"; name[3]="cold"; name[4]="repeat"
}
function fail(x) { print "progress: " x > "/dev/stderr"; bad=1; exit 1 }
function number(x) { return x~/^[0-9]+$/ && x<9007199254740992 }
FNR==1 {
    if($1!="case")fail("missing header")
    if(ARGIND==1){
        if($6!="tree" || $7!="lower")fail("wrong target columns")
    }else if(ARGIND>4 || $2!="trial" || $9!="lower" || $14!="work" || $15!="verify_work" ||
             $16!="cumulative_work" || $17!="cumulative_verify_work" ||
             $19!="solve_work" || $20!="solve_verify_work" || $22!="pilot_lower" ||
             $25!="final_lower")fail("wrong stage columns")
    next
}
ARGIND==1 {
    if($1 in target || !number($7) || !number($6) || $7>$6) fail("bad target")
    cases[++n]=$1; target[$1]=$7
    next
}
{
    if(!($1 in target))fail("unknown case")
    k=ARGIND SUBSEP $1
    if(!(k in seen)){
        if($2 in trials) fail("repeated trial")
        trials[$2]=1;seen[k]=$2;status[k]=$3;total[k]=$19;checks[k]=$20;final[k]=$25
        if(!number($25)){
            if($3=="optimal" || $3=="bounded")fail("missing endpoint")
        }else{
            if($3!="bounded" && $3!="optimal")fail("unverified")
            if(!number($14)||!number($15)||!number($16)||!number($17)||$16<$14||$17<$15)
                fail("no opening charge")
            work[k,0]=$16-$14; verify[k,0]=$17-$15
            low[k,0]=$22; which[k,0]="pilot"
        }
    }
    if(seen[k]!=$2 || status[k]!=$3 || total[k]!=$19 || checks[k]!=$20 || final[k]!=$25)
        fail("trial changed")
    if(!number($25))next
    i=++count[k]
    if(!number($14)||!number($15)||!number($16)||!number($17)||
       $16!=work[k,i-1]+$14||$17!=verify[k,i-1]+$15)fail("charge mismatch")
    work[k,i]=$16;verify[k,i]=$17;low[k,i]=$9;which[k,i]=$5
}
function emit(id,q,b,kind,    k,i,last,best,state) {
    k=q SUBSEP id
    if(!number(final[k])){
        print id,name[q],kind,b,status[k],"-","-","-","-","-","-","-","-","-","-"
        return
    }
    best="-";last=-1
    for(i=0;i<=count[k] && work[k,i]<=b;++i){
        last=i
        if(number(low[k,i]) && (best=="-" || low[k,i]>best))best=low[k,i]
    }
    state=total[k]>=b?"covered":status[k]=="optimal"?"closed":"ended"
    if(last<0){
        print id,name[q],kind,b,state,"-","-","-","-","-","-",total[k],checks[k],final[k],target[id]
    }else{
        print id,name[q],kind,b,state,last,which[k,last],work[k,last],verify[k,last],best,
          (best=="-"?"-":target[id]-best),total[k],checks[k],final[k],target[id]
    }
}
END{
    if(bad)exit 1
    if(ARGIND!=4 || !n)fail("expected targets and three panels")
    print "case","panel","budget","cap","coverage","completed","last_policy","charged_work",
          "charged_verify","stage_best","shortfall","total_work","total_verify","final_checked","target"
    for(j=1;j<=n;++j){
        id=cases[j];common=-1
        for(q=2;q<=4;++q){
            k=q SUBSEP id
            if(!(k in seen))fail("missing case")
            if(!number(final[k])){common=-2;continue}
            if(work[k,count[k]]!=total[k] || verify[k,count[k]]!=checks[k])fail("total mismatch")
            if(common==-1||total[k]<common)common=total[k]
        }
        for(q=2;q<=4;++q){
            if(common>=0)emit(id,q,common,"common")
            for(t=1;t<=m;++t)emit(id,q,limit[t]*1e9,"fixed")
        }
    }
}
