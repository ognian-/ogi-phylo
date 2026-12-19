# GNU awk. Inputs in order: frozen marks, audited launches, stage traces.
# Each receipt is charged at the first *completed* crossing. Sum only
# disjoint work counters. Stage timings cover different intervals.
BEGIN {
    FS=OFS="\t"
    CONVFMT=OFMT="%.17g"
    marks[1]="native"; marks[2]="strongest"; marks[3]="final"
}
function fail(x) { print "crossings: " x > "/dev/stderr"; invalid=1; exit 1 }
function number(x) { return x~/^(0|[1-9][0-9]*)$/ && x+0<9007199254740992 }
function sample(t,stage,policy,lower,p,v,elapsed,wall,   i,j) {
    if(lower=="-")return
    if(!number(lower)||lower+0>finish[t]+0||!number(p)||!number(v))fail("unusable receipt " t)
    for(i=1;i<=3;i++){
        j=t SUBSEP i
        if((j in when) || lower+0 < threshold[j]+0)continue
        when[j]=stage; method[j]=policy; level[j]=lower
        cost[j]=p; check[j]=v; latency[j]=elapsed; time_at[j]=wall
    }
}
FNR==1 {
    if($1!="case")fail("missing header")
    if(ARGIND==1){
        if($6!="tree"||$7!="lower"||$8!="native_lower")fail("wrong target table")
    }else if(ARGIND==2){
        if($2!="trial"||$15!="status"||$16!="tree"||$18!="lower"||$23!="tree_gate"||
           $26!="both"||$29!="work"||$30!="verify_work"||$31!="elapsed_ns"||
           $39!="optimization_ns"||$41!="solve_wall_ns"||$48!="replay_wall_ns"||$60!="seed")fail("wrong run table")
    }else if(ARGIND==3){
        if($2!="trial"||$4!="stage"||$9!="lower"||$16!="cumulative_work"||$17!="cumulative_verify_work"||
           $18!="stage_elapsed_ns"||$22!="pilot_lower"||$25!="final_lower"||$37!="end_ns"||
           $45!="pilot_work"||$46!="pilot_verify_work"||$47!="pilot_elapsed_ns")fail("wrong stage table")
    }else fail("unexpected input")
    width=NF
    next
}
NF!=width {fail("incomplete record")}
ARGIND==1 {
    if($1 in target||!number($7)||!number($8)||$7+0<$8+0)fail("bad target")
    target[$1]=$7; baseline[$1]=$8
    next
}
ARGIND==2 {
    t=$2
    if(!($1 in target)||t in which||$13!=target[$1]||$14!=baseline[$1])fail("inconsistent launch " t)
    trials[++n]=t; which[t]=$1; status[t]=$15; finish[t]=$18
    threshold[t,1]=$14; threshold[t,2]=$13; threshold[t,3]=$18
    verified[t]=($15=="bounded"||$15=="optimal")
    total[t]=$29; checks[t]=$30; elapsed[t]=$31; optimize[t]=$39
    solve_wall[t]=$41; verify_wall[t]=$48
    tree[t]=$16; tree_gate[t]=$23; gate[t]=$26
    if(verified[t]&&(!number($18)||!number($29)||!number($30)||!number($31)))fail("incomplete verified run " t)
    next
}
ARGIND==3 {
    t=$2
    if(!(t in which)||which[t]!=$1||status[t]!=$3)fail("foreign stage " t)
    if(!verified[t]){seen[t]++;next}
    if($19!=total[t]||$20!=checks[t]||$25!=finish[t]||!number($16)||!number($17))
        fail("trial changed " t)
    if($4!="-"&&(!number($4)||$4+0!=seen[t]+0))fail("noncontiguous stage " t)
    if(terminal[t]++)fail("stage follows terminal " t)
    if($4!="-")terminal[t]=0
    if(!number($14)||!number($15))fail("missing stage charge " t)
    if(!seen[t]++){
        prior[t]=$16-$14; checked[t]=$17-$15
        if(prior[t]<0||checked[t]<0)fail("negative opening " t)
        if($22!="-"){
            if(!number($45)||!number($46)||$45+0>prior[t]||$46+0>checked[t])
                fail("bad evidence cost " t)
            sample(t,"pilot","evidence",$22,$45,$46,$47,"-")
        }
    }
    prior[t]+=$14; checked[t]+=$15
    if($16+0!=prior[t]||$17+0!=checked[t])fail("stage charge mismatch " t)
    if($37!="-"){
        if(!number($37)||$37+0<clock_at[t]+0||$37+0>elapsed[t]+0)fail("stage clock " t)
        clock_at[t]=$37
    }
    sample(t,$4,$5,$9,$16,$17,$18,$37)
}
END {
    if(invalid)exit 1
    if(ARGIND!=3||!n)fail("expected targets, launches and stages")
    print "case","trial","status","mark","threshold","crossing","stage","policy","lower",
        "producer","verify","total","receipt_elapsed_ns","end_ns","remaining_producer","remaining_verify",
        "solve_work","solve_verify","solve_elapsed_ns","optimization_ns","solve_wall_ns","replay_wall_ns",
        "final_lower","literal_tree","tree_gate","both"
    for(q=1;q<=n;q++){
        t=trials[q]
        if(!seen[t])fail("missing launch " t)
        if(verified[t]&&(prior[t]!=total[t]||checked[t]!=checks[t]||!((t,3) in when)))
            fail("unexplained charges or missing endpoint " t)
        for(i=1;i<=3;i++){
            j=t SUBSEP i
            hit=(j in when)
            state=hit?"hit":verified[t]?"miss":"failed"
            if(verified[t]&&hit!=(finish[t]+0>=threshold[j]+0))fail("inconsistent crossing " t)
            print which[t],t,status[t],marks[i],threshold[j],state,(hit?when[j]:"-"),
                (hit?method[j]:"-"),(hit?level[j]:"-"),(hit?cost[j]:"-"),(hit?check[j]:"-"),
                (hit?cost[j]+check[j]:"-"),(hit?latency[j]:"-"),(hit?time_at[j]:"-"),
                (hit?total[t]-cost[j]:"-"),(hit?checks[t]-check[j]:"-"),
                total[t],checks[t],elapsed[t],optimize[t],solve_wall[t],verify_wall[t],
                finish[t],tree[t],tree_gate[t],gate[t]
        }
    }
}
