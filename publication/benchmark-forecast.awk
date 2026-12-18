# R10 retrospective, matched counterfactual predictions. One fold per
# dataset, including all its banks and cold starts. Never used by verify.
function fail(msg) { bad=1; print "forecast: " msg >"/dev/stderr"; exit 1 }
function value(key) { if (!(key in col)) fail("missing " key); return $(col[key]) }
function min(x,y) {return x<y ? x : y}
function max(x,y) {return x>y ? x : y}
function ratio(x,y) {return y ? x/y : 0}
function turnover(k) {
    return ratio(value(k "_added")+value(k "_removed"),value(k)+value("prior_" k))
}
function first(n,  d,p,x,y) {
    # Only the plain control's first pre-action frame can reach this path.
    d=value("charge_d"); p=value("prior_charge_d")
    x=ratio(value("charge_n"),d)
    y=ratio(value("prior_charge_n"),p)
    feature[n,1]=d ? max(0,min(1,value("lower")-x-value("bonus")/d)) : 0
    feature[n,2]=value("restored")=="true"
    feature[n,3]=value("full")=="true"
    feature[n,4]=!d
    feature[n,5]=!(d && p)
    feature[n,6]=d && p ? max(-1,min(1,x-y)) : 0
    feature[n,7]=turnover("paid")
    feature[n,8]=turnover("binding")
    feature[n,9]=min(1,value("prior_repair_work")/cap[n])
    feature[n,10]=min(1,value("prior_repairs")/4)
    feature[n,11]=min(1,value("point_age")/4)
    feature[n,12]=min(1,value("prior_point_age")/4)
    feature[n,13]=min(1,value("stale")/4)
    ready[n]=entry[n]+value("work")
    printf "%s\t%s\t%s",n,group[n],ready[n] > "features.tsv"
    for (j=1;j<=13;j++) printf "\t%.12g",feature[n,j] > "features.tsv"
    print "" > "features.tsv"
}
function kernel(n,m,k,   d,i,x) {
    for(i=1;i<=k;i++) {
        x=feature[n,i]-feature[m,i]
        d+=x*x
    }
    return exp(-d/2)
}
# With no test parent, compute the hindsight best constant action.
function choose(n,k,q,  a,i,m,w,norm,g,e) {
    norm=k ? 1 : 0
    for(i=1;i<=N;i++) {
        m=order[i]
        if (!eligible[m,q] || (n!="" && group[m]==group[n])) continue
        w=(k ? kernel(n,m,k) : 1)/weight[group[m]]
        norm+=w
        g+=w*(score[m,"guards",q]-score[m,"plain",q])
        e+=w*(score[m,"early",q]-score[m,"plain",q])
    }
    if (!norm) fail("no training fold")
    predG=g/norm; predE=e/norm
    return (g<=0 && e<=0) ? "plain" : g>=e ? "guards" : "early"
}
BEGIN {
    FS=OFS="\t"; OFMT="%.12g"
    split("plain guards early refit deferred temporal",arms," ")
    policies=split("plain guards early refit deferred temporal train_best static history hindsight oracle",pol," ")
    print "name","case","work","ceiling","restored","full","no_fit","no_pair","movement","paid_churn","binding_churn","repair_cost","repairs","age","prior_age","stale" >"features.tsv"
    print "name","case","arm","cap","work","starter","q1","q2","q3","final","frames","dropped" >"horizons.tsv"
    print "name","case","quarter","ready","eligible","reason","earliest_fit","latest_fit" >"coverage.tsv"
    print "name","case","quarter","policy","arm","lower","vs_plain","vs_train_best","regret","predicted_guards","predicted_early" >"predictions.tsv"
    print "quarter","policy","case","n","vs_plain","vs_train_best","regret","best_or_tied","plain","guards","early" >"means.tsv"
    print "quarter","policy","n","datasets","informative","vs_plain","vs_train_best","regret","best_or_tied","plain","guards","early" >"summary.tsv"
}
FNR==1 {
    for (i in col) delete col[i]
    for (i=1;i<=NF;i++) col[$i]=i
    next
}
FILENAME==ARGV[1] {
    n=value("name"); a=value("arm"); b=n SUBSEP a
    if (b in total) fail(n "/" a " repeated")
    matchkey=value("case") FS value("mode") FS value("source_sha256") FS value("parent_proof") FS value("parent_state") FS value("work_cap") FS value("starter_lower") FS value("upper") FS value("certify_work")
    if (!(n in group)) {
        order[++N]=n
        group[n]=value("case")
        identity[n]=matchkey
        cap[n]=value("work_cap")+0
        base[n]=value("starter_lower")+0
        entry[n]=value("certify_work")+0
    } else if (identity[n]!=matchkey) fail(n " unmatched starts")
    total[b]=value("work")+0
    final[b]=value("lower")+0
    expected[b]=value("count")+0
    drops[b]=value("dropped")+0
    if (value("mode")=="late" && value("restored")!="true") unavailable[n]="unrestored"
    if (!expected[b]) unavailable[n]="missing"
    if (base[n]>final[b] || entry[n]>total[b] || total[b]>cap[n] ||
        entry[n]+value("improvement_work")!=total[b]) fail(n " invalid endpoint")
    for(q=1;q<=4;q++) {
        t=cap[n]*q/4
        score[b,q]=total[b]<=t ? final[b] : entry[n]<=t ? base[n] : ""
    }
    next
}
{
    n=value("name"); a=value("arm"); b=n SUBSEP a
    f=value("frame"); t=entry[n]+value("work")
    if (!(b in total) || ++frames[b]!=f || t<last[b] || t>total[b]) fail(n "/" a " inconsistent frame work")
    last[b]=t
    if (f==1) {
        # Match every state variable. Work is an observation timestamp,
        # not a feature. Preserve each arm's own charges for alignment.
        if (!(n in earliest) || t<earliest[n]) earliest[n]=t
        if (t>latest[n]) latest[n]=t
        initial[b]=$4
        for(i=6;i<NF;i++) initial[b]=initial[b] FS $i
        if(a=="plain") first(n)
    }
    for(q=1;q<=4;q++)
        if(t<=cap[n]*q/4 && total[b]>cap[n]*q/4)
            score[b,q]=max(base[n],min(value("lower"),final[b]))
}
END {
    if (bad) exit 1
    for (i=1;i<=N;i++) {
        n=order[i]
        for (h=1;h<=6;h++) {
            a=arms[h]; b=n SUBSEP a
            if (!(b in total) || frames[b]+0!=expected[b]) fail(n "/" a " missing trial or count mismatch")
            if (!unavailable[n] && initial[b]!=initial[n,"plain"]) fail(n "/" a " different pre-action data")
            print n,group[n],a,cap[n],total[b],base[n],score[b,1],score[b,2],score[b,3],score[b,4],frames[b]+0,drops[b] >"horizons.tsv"
        }
    }
    for(q=1;q<=4;q++) {
        G=parents=0
        for(c in weight) delete weight[c]
        for(i=1;i<=N;i++) {
            n=order[i]
            reason=unavailable[n]
            if (!reason && ready[n]>cap[n]*q/4) reason="before-fit"
            if (entry[n]>cap[n]*q/4) reason="before-starter"
            eligible[n,q]=reason==""
            print n,group[n],q,ready[n],eligible[n,q],reason ? reason : "-",earliest[n],latest[n] >"coverage.tsv"
            if (eligible[n,q]) {
                if (!weight[group[n]]++) folds[++G]=group[n]
                ++parents
            }
        }
        if (G<2) {
            if(q==4) fail("need at least two datasets with complete observations")
            continue
        }
        common=choose("",0,q)
        informative=0
        for (i0=1;i0<=N;i0++) {
            n=order[i0]; c=group[n]
            if (!eligible[n,q]) continue
            best="plain"; lb=score[n,best,q]
            for(h=2;h<=3;h++) {
                a=arms[h]
                if (score[n,a,q]>lb) {best=a; lb=score[n,a,q]}
            }
            if(score[n,"plain",q]!=lb || score[n,"guards",q]!=lb || score[n,"early",q]!=lb) ++informative
            training=choose(n,0,q)
            for(h=1;h<=policies;h++) {
                p=pol[h]; predG=predE="-"
                if (p=="train_best") a=choose(n,0,q)
                else if (p=="static") a=choose(n,4,q)
                else if (p=="history") a=choose(n,13,q)
                else if (p=="hindsight") a=common
                else if (p=="oracle") a=best
                else a=p
                v=score[n,a,q]; diff=v-score[n,"plain",q]; delta=v-score[n,training,q]
                print n,c,q,p,a,v,diff,delta,lb-v,predG,predE >"predictions.tsv"
                k=q SUBSEP p SUBSEP c
                gains[k]+=diff; extra[k]+=delta; regret[k]+=lb-v; hits[k]+=v>=lb
                decisions[k,a]++; picks[q,p,a]++
            }
        }
        for(h=1;h<=policies;h++) {
            p=pol[h]; x=y=z=nh=0
            for(l=1;l<=G;l++) {
                c=folds[l]; k=q SUBSEP p SUBSEP c; size=weight[c]
                print q,p,c,size,gains[k]/size,extra[k]/size,regret[k]/size,hits[k],decisions[k,"plain"]+0,decisions[k,"guards"]+0,decisions[k,"early"]+0 >"means.tsv"
                x+=gains[k]/size; y+=extra[k]/size; z+=regret[k]/size; nh+=hits[k]
            }
            print q,p,parents,G,informative,x/G,y/G,z/G,nh,picks[q,p,"plain"]+0,picks[q,p,"guards"]+0,picks[q,p,"early"]+0 >"summary.tsv"
        }
    }
}
