# GNU awk. Compare each R18 trajectory with the corresponding R17
# panel at its actual producer spend and at its requested limit.
# Inputs: R17 cold runs, R17 repeat runs, R18 cold stages, R18 repeat stages.
BEGIN {
    FS=OFS="\t"
    CONVFMT=OFMT="%.17g"
    panel[1]="cold"; panel[2]="repeat"
}
function fail(x) { print "progress: " x > "/dev/stderr"; invalid=1; exit 1 }
function number(x) { return x~/^[0-9]+$/ && x+0<9007199254740992 }
function sample(k,stage,lower,producer,verify,    b) {
    if(lower=="-")return
    if(!number(lower)||!number(producer)||!number(verify))fail("bad stage")
    for(b=1;b<=2;++b){
        if(producer+0>cap[k,b]+0 || ((k,b) in best && lower+0<=best[k,b]+0))continue
        best[k,b]=lower; at[k,b]=stage; work[k,b]=producer; checks[k,b]=verify
    }
}
FNR==1 {
    if($1!="case"||$2!="trial"||ARGIND>4)fail("bad input")
    if(ARGIND<=2){
        if($7!="work_limit"||$18!="lower"||$29!="work")fail("wrong R17 table")
    }else if($9!="lower"||$16!="cumulative_work"||$17!="cumulative_verify_work"||
             $22!="pilot_lower"||$25!="final_lower"||$45!="pilot_work"||
             $46!="pilot_verify_work")fail("wrong R18 table")
    next
}
ARGIND<=2 {
    k=ARGIND SUBSEP $1
    if(k in previous || !number($7)||!number($18)||!number($29)||$29+0>$7+0)fail("bad R17 row")
    order[++n]=k; name[k]=$1; group[k]=panel[ARGIND]
    previous[k]=$18; cap[k,1]=$29; cap[k,2]=$7
    next
}
{
    k=(ARGIND-2) SUBSEP $1
    if(!(k in previous))fail("unknown case")
    if(!(k in trial)){
        if($2 in seen)fail("duplicate trial")
        seen[$2]=1
        trial[k]=$2; final[k]=$25
        if($3=="optimal"||$3=="bounded")sample(k,"pilot",$22,$45,$46)
    }
    if(trial[k]!=$2||final[k]!=$25)fail("trial changed")
    if($3=="optimal"||$3=="bounded")sample(k,$4=="-" ? "terminal" : $4,$9,$16,$17)
}
END {
    if(invalid)exit 1
    if(ARGIND!=4||!n)fail("expected two runs and two stage tables")
    print "panel","case","trial","R17_lower","threshold","producer_cap","first_stage",
          "producer","verify","R18_best","change","R18_final"
    for(i=1;i<=n;++i){
        k=order[i]
        if(!(k in trial))fail("missing R18 case")
        for(b=1;b<=2;++b){
            label=(b==1 ? "spent" : "limit")
            if((k,b) in best){
                if(best[k,b]+0>final[k]+0)fail("stage exceeds final")
                print group[k],name[k],trial[k],previous[k],label,cap[k,b],at[k,b],work[k,b],
                      checks[k,b],best[k,b],best[k,b]-previous[k],final[k]
            }else print group[k],name[k],trial[k],previous[k],label,cap[k,b],"-","-","-","-","-",final[k]
        }
    }
}
