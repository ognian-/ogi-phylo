# R11 fixed analysis. Hold out every lineage in a dataset together.
# Input tables are made by benchmark-activation.sh after proof-only replay.
function fail(s) { bad=1; print "activation: " s > "/dev/stderr"; exit 1 }
function field(k) { if (!(k in col)) fail("missing " k); return $(col[k]) }
function yes(k,  v) {
    v=field(k)
    if(v!="true" && v!="false") fail("bad flag " k)
    return v=="true"
}
function ratio(x,y) { return y ? x/y : 0 }
function clip(x) { return x>1 ? 1 : (x< -1 ? -1 : x) }
function absval(x) { return x<0 ? -x : x }
function churn(k) { return ratio(f[k "_added"]+f[k "_removed"],f[k]+f["prior_" k]) }
function build_features(n,  d,p,x,y,i) {
    # Only the no-intervention arm's trigger frame can supply predictors.
    d=f["charge_d"]; p=f["prior_charge_d"]
    x=ratio(f["charge_n"],d)
    y=ratio(f["prior_charge_n"],p)
    F[n,1]=clip(f["lower"]-x-ratio(f["bonus"],d))
    F[n,2]=f["restored"]=="true"
    F[n,3]=f["full"]=="true"
    F[n,4]=!(d && p)
    F[n,5]=d && p ? clip(x-y) : 0
    F[n,6]=churn("paid")
    F[n,7]=churn("binding")
    F[n,8]=clip(f["prior_repair_work"]/cap[n])
    F[n,9]=clip(f["prior_repairs"]/4)
    F[n,10]=clip(f["point_age"]/4)
    F[n,11]=clip(f["prior_point_age"]/4)
    F[n,12]=clip(f["stale"]/4)
    F[n,13]=ratio(f["paid"],rows[n])
    F[n,14]=ratio(f["binding"],f["columns"])
    F[n,15]=clip(checks[n]/4)
    F[n,16]=clip(rounded[n]/4)
    F[n,17]=ratio(violated[n],dormant[n])
    F[n,18]=ratio(realviol[n],dormant[n])
    F[n,19]=ratio(hintviol[n],dormant[n])
    F[n,20]=direct[n]/(1000000+direct[n])
    F[n,21]=residual[n]/(1000000+residual[n])
    F[n,22]=share[n]/1000000
    F[n,23]=ratio(top[n]-overlap[n],top[n])
}
function trace(n,a,file,  b,s,t,j,i,x,y,z,k,v,len,pairs,frames,token,prefix,last,found) {
    b=n SUBSEP a
    if ((getline s < file)!=1 || (getline t < file)!=0) fail(file " noncanonical temporal report")
    close(file)
    if (!sub(/^.*"frames":\[/,"",s) || !sub(/\]}$/,"",s)) fail(file " bad frames")
    if(s!="") {
        if(!sub(/^{/,"",s) || !sub(/}$/,"",s)) fail(file " bad array")
        len=split(s,frames,/},{/)
    }
    if(len+0!=expected[b]) fail(file " frame count mismatch")
    for(i=1;i<=len;i++) {
        if(split(frames[i],pairs,",")!=nf) fail(file " unexpected frame extent")
        for(j=1;j<=nf;j++) {
            if(split(pairs[j],token,":")!=2 || token[1]!="\"" keys[j] "\"") fail(file " wrong frame field " keys[j])
            v=token[2]; k=keys[j]
            if(k=="action") {
                if(v !~ /^"(ordinary|guard|same|probe|frozen|refit|stop)"$/) fail(file " bad action")
                gsub(/"/,"",v)
            } else if(v !~ /^(true|false|[0-9]+)$/) fail(file " invalid frame value")
            f[k]=v
        }
        if(f["work"]+0<last || f["work"]+0>search[b]) fail(file " bad work ordering")
        last=f["work"]+0
        if(!triggered[b] || found) continue
        # Compare *all* earlier state, ignoring timestamps, which include
        # variable length receipt metadata. Never include a later frame.
        for(j=1;j<nf;j++) if(keys[j]!="work") prefix=prefix "|" f[keys[j]]
        if(last!=trigger[b] || f["pass"]!=pass[b]) {
            prefix=prefix "|" f["action"]
            continue
        }
        if(f["near"]!="true" || f["lower"]!=base[b] || f["action"]!=expected_action[a])
            fail(file " inconsistent trigger")
        found=i
        state[b]=state[b] prefix
        if(a=="none") build_features(n)
    }
    if(triggered[b] && !found) unavailable[n]="missing-frame"
}
function kernel(n,m,k,   i,d) {
    for(i=1;i<=k;i++) d+=absval(F[n,i]-F[m,i])
    return exp(-d/2)
}
# Normalize within each training dataset before weighting it by proximity.
# k=0 is the training-only best constant. n="" allows hindsight summaries.
function predict(n,a,k,target,  i,m,b,g,w,den,sum) {
    for(i=1;i<=N;i++) {
        m=order[i]; g=group[m]; b=m SUBSEP a
        if (!eligible[m] || (n!="" && g==group[n])) continue
        if(target!="rate" && (!labels[b] || !dormant[m])) continue
        w=kernel(n,m,k)/(target=="rate" ? count[g] : labeled[g,a])
        den+=w
        sum+=w*(target=="rate" ? effect[b] :
                (target=="count" ? payments[b] : mass[b])/dormant[m])
    }
    if(!den) return target!="rate" && !dormant[n] ? 0 : "-"
    return sum/den*(target=="rate" ? 1 : dormant[n])
}
function select_arm(n,k,  best,h,a,y,chosen) {
    for(h=1;h<=A;h++) {
        a=arm[h]; y=predict(n,a,k,"rate")
        if(y!="-" && (!chosen || y>best)) {
            best=y; chosen=a
        }
    }
    return chosen
}
function row_stats(n,a,  b) {
    b=n SUBSEP a
    print n,group[n],a,base[b],final[b],work[b],cost[b],verify[b],replay[b],rate[b],effect[b], \
        final[b]-final[n,"none"],labels[b],(labels[b]?payments[b]:"-"),(labels[b]?mass[b]:"-") > "outcomes.tsv"
    if(!labels[b] || !top[n]) return
    print n,group[n],a,top[n],overlap[n],payments[b],mass[b],direct_count[b],residual_count[b], \
        direct_mass[b],residual_mass[b],residual_count[b]-direct_count[b],residual_mass[b]-direct_mass[b] > "ranking.tsv"
    paired[a,group[n]]++
    hits[a,group[n]]+=residual_count[b]-direct_count[b]
    captured[a,group[n]]+=residual_mass[b]-direct_mass[b]
}
BEGIN {
    FS=OFS="\t"; OFMT=CONVFMT="%.12g"
    A=split("none same frozen refit integer",arm," ")
    split("guard same frozen refit probe",actions," ")
    for(h=1;h<=A;h++) expected_action[arm[h]]=actions[h]
    M=split("train_best direct residual",model," ")
    dimensions["train_best"]=0; dimensions["direct"]=20; dimensions["residual"]=23
    P=split("none same frozen refit integer train_best direct residual hindsight oracle",policy," ")
    T=split("rate count mass",targets," ")
    nf=split("pass work lower bonus stale full near restored paid prior_paid paid_added paid_removed binding prior_binding binding_added binding_removed columns charge_n charge_d prior_charge_n prior_charge_d prior_repair_work prior_repairs point_age prior_point_age point_live action",keys," ")
    controls=split("trigger_pass trigger_lower trigger_rows trigger_columns observed fingerprint dormant checked rounded violated checked_violated rounded_violated top_k overlap direct_mean residual_mean spectral_share",pre," ")
    print "name","case","status","triggered","frozen","evaluated","completed","dropped","min_trigger_work","max_trigger_work","production","internal_verify","independent_replay" > "coverage.tsv"
    print "name","case","ceiling","restored","full","no_prior","movement","paid_churn","binding_churn","repair_cost","repairs","age","prior_age","stale","paid_share","binding_share","checked","rounded","violated","checked_violated","rounded_violated","direct_mean","residual_mean","spectral_share","disagreement" > "features.tsv"
    print "name","case","arm","trigger_lower","final","work","pretrigger_work","internal_verify","replay","rate","vs_none","lb_vs_none","evaluated","activated","mass" > "outcomes.tsv"
    print "name","case","arm","k","overlap","activated","mass","direct_hits","residual_hits","direct_mass","residual_mass","delta_hits","delta_mass" > "ranking.tsv"
    print "name","case","arm","model","rate_prediction","rate_actual","count_prediction","count_actual","mass_prediction","mass_actual" > "predictions.tsv"
    print "name","case","policy","selected","lower","vs_none","vs_train_best","rate_vs_none","rate_vs_train_best","regret","work","internal_verify","replay" > "decisions.tsv"
    print "policy","parents","datasets","lb_vs_none","lb_vs_train_best","rate_vs_none","rate_vs_train_best","regret","best_or_tied","production","internal_verify","independent_replay" > "summary.tsv"
    print "model","target","trials","datasets","macro_mae" > "accuracy.tsv"
    print "arm","parents","datasets","residual_minus_direct_hits","residual_minus_direct_mass" > "paired.tsv"
}
FILENAME==ARGV[1] && FNR==1 {
    for(i=1;i<=NF;i++) {
        if($i in col) fail("duplicate field " $i)
        col[$i]=i
    }
    width=NF
    next
}
FILENAME==ARGV[1] {
    if(NF!=width) fail("bad table row")
    n=field("name"); a=field("arm"); b=n SUBSEP a
    if(!(a in expected_action) || (b in work) || field("activation_mode")!=a) fail(n "/" a " repeated or invalid")
    key=field("case") FS field("mode") FS field("source_sha256") FS field("parent_proof") FS field("parent_state") FS field("work_cap") FS field("starter_lower") FS field("starter_work_limit") FS field("starter_blocks") FS field("starter_intrinsic") FS field("upper")
    if(!(n in group)) {
        order[++N]=n
        group[n]=field("case"); matchkey[n]=key; cap[n]=field("work_cap")+0
    } else if(matchkey[n]!=key) fail(n " unmatched starting data")
    if(field("mode")=="late" && !yes("restored")) unavailable[n]="unrestored"
    expected[b]=field("count")+0; dropped[n]+=field("dropped")
    triggered[b]=yes("triggered"); triggers[n]+=triggered[b]
    freezes[n]+=yes("frozen"); completed[n]+=yes("intervention_complete")
    labels[b]=yes("evaluated"); evaluated[n]+=labels[b]
    pass[b]=field("trigger_pass")+0; trigger[b]=field("trigger_work")+0
    base[b]=field("trigger_lower")+0; final[b]=field("lower")+0
    work[b]=field("work")+0; verify[b]=field("verify_work")+0; replay[b]=field("replay_work")+0
    search[b]=field("improvement_work")+0
    cost[b]=field("certify_work")+trigger[b]
    production[n]+=work[b]; internal[n]+=verify[b]; external[n]+=replay[b]
    if(work[b]!=search[b]+field("certify_work") || work[b]>cap[n] ||
       trigger[b]>search[b] || field("intervention_work")+0>search[b] ||
       field("activation_work")+0>search[b]) fail(n "/" a " inconsistent charges")
    if(triggered[b]) {
        if(!(n in earliest) || earliest[n]>cost[b]) earliest[n]=cost[b]
        if(latest[n]<cost[b]) latest[n]=cost[b]
    }
    for(j=1;j<=controls;j++) state[b]=state[b] "|" field(pre[j])
    if(a=="none") {
        rows[n]=field("trigger_rows")+0
        dormant[n]=field("dormant")+0; checks[n]=field("checked")+0; rounded[n]=field("rounded")+0
        direct[n]=field("direct_mean")+0; residual[n]=field("residual_mean")+0
        violated[n]=field("violated")+0; realviol[n]=field("checked_violated")+0
        hintviol[n]=field("rounded_violated")+0; share[n]=field("spectral_share")+0
        top[n]=field("top_k")+0; overlap[n]=field("overlap")+0
    }
    payments[b]=field("activated")+0; mass[b]=field("activated_mass")/1000000
    direct_count[b]=field("direct_hits")+0; residual_count[b]=field("residual_hits")+0
    direct_mass[b]=field("direct_mass")/1000000; residual_mass[b]=field("residual_mass")/1000000
    if(labels[b] && (!yes("frozen") || payments[b]>field("dormant")+0 ||
       direct_count[b]>payments[b] || residual_count[b]>payments[b] ||
       direct_count[b]>field("top_k")+0 || residual_count[b]>field("top_k")+0 ||
       direct_mass[b]>mass[b] || residual_mass[b]>mass[b])) fail(n "/" a " invalid labels")
    next
}
{
    n=$1; a=$2; b=n SUBSEP a
    if(!(b in work) || seen[b]++ || NF!=3) fail(n "/" a " invalid record")
    trace(n,a,$3)
}
END {
    if(bad) exit 1
    if(!N) fail("no trials")
    for(i=1;i<=N;i++) {
        n=order[i]; g=group[n]
        for(h=1;h<=A;h++) if(!seen[n,arm[h]]) fail(n " incomplete campaign")
        reason=unavailable[n]
        if(!reason && triggers[n]!=A) reason=triggers[n] ? "partial-trigger" : "no-trigger"
        if(!reason && freezes[n]!=A) reason="unfrozen"
        if(!reason) for(h=2;h<=A;h++)
            if(state[n,arm[h]]!=state[n,"none"]) reason="different-prefix"
        if(!reason) reason="matched"
        print n,g,reason,triggers[n],freezes[n],evaluated[n],completed[n],dropped[n], \
            (triggers[n]?earliest[n]:"-"),(triggers[n]?latest[n]:"-"),production[n],internal[n],external[n] > "coverage.tsv"
        if(reason!="matched") continue
        eligible[n]=1; ++included
        if(!count[g]++) groups[++G]=g
        printf "%s\t%s",n,g > "features.tsv"
        for(j=1;j<=23;j++) printf "\t%.12g",F[n,j] > "features.tsv"
        print "" > "features.tsv"
        for(h=1;h<=A;h++) {
            a=arm[h]; b=n SUBSEP a
            if(labels[b] && dormant[n]) ++labeled[g,a]
            rate[b]=1e9*(final[b]-base[b])/work[b]
            effect[b]=rate[b]-rate[n,"none"]
            if(h==1 || effect[b]>effect[n,oracle[n]]) oracle[n]=a
            row_stats(n,a)
        }
    }
    # Keep unmatched and untriggered starts in the audit. A single
    # matched dataset permits paired scoring but cannot test transfer.
    for(h=1;h<=A;h++) {
        a=arm[h]; nd=nh=dh=dm=0
        for(j=1;j<=G;j++) {
            g=groups[j]; w=paired[a,g]
            if(!w) continue
            nd++; nh+=w; dh+=hits[a,g]/w; dm+=captured[a,g]/w
        }
        print a,nh,nd,(nd?dh/nd:"-"),(nd?dm/nd:"-") > "paired.tsv"
    }
    if(G<2) {
        print "Insufficient matched datasets for holdout scoring" > "/dev/stderr"
        exit 0
    }
    best_fixed=select_arm("",0)
    for(i=1;i<=N;i++) {
        n=order[i]
        if(!eligible[n]) continue
        g=group[n]
        for(j=1;j<=M;j++) {
            m=model[j]; k=dimensions[m]
            selected[m]=select_arm(n,k)
            for(h=1;h<=A;h++) {
                a=arm[h]; b=n SUBSEP a
                actual[1]=effect[b]; actual[2]=labels[b] ? payments[b] : "-"
                actual[3]=labels[b] ? mass[b] : "-"
                for(t=1;t<=T;t++) {
                    y=predict(n,a,k,targets[t]); pred[t]=y
                    if(actual[t]=="-" || y=="-") continue
                    errors[g,m,t]+=absval(actual[t]-y)
                    examples[g,m,t]++
                }
                print n,g,a,m,pred[1],actual[1],pred[2],actual[2],pred[3],actual[3] > "predictions.tsv"
            }
        }
        selected["hindsight"]=best_fixed
        selected["oracle"]=oracle[n]
        best=selected["train_best"]
        for(j=1;j<=P;j++) {
            p=policy[j]; a=j<=A ? p : selected[p]; b=n SUBSEP a
            delta=final[b]-final[n,"none"]
            relative=final[b]-final[n,best]
            advantage=effect[b]-effect[n,best]
            regret=effect[n,oracle[n]]-effect[b]
            print n,g,p,a,final[b],delta,relative,effect[b],advantage,regret,work[b],verify[b],replay[b] > "decisions.tsv"
            w=1/(count[g]*G)
            gain[p]+=delta*w; relative_gain[p]+=relative*w; reward[p]+=effect[b]*w
            relative_rate[p]+=advantage*w; loss[p]+=regret*w; ties[p]+=(regret==0)
            prod[p]+=work[b]; verified[p]+=verify[b]; rechecked[p]+=replay[b]
        }
    }
    for(j=1;j<=P;j++) {
        p=policy[j]
        print p,included,G,gain[p],relative_gain[p],reward[p],relative_rate[p],loss[p],ties[p], \
              prod[p],verified[p],rechecked[p] > "summary.tsv"
    }
    for(j=1;j<=M;j++) for(t=1;t<=T;t++) {
        m=model[j]; nd=ne=error_sum=0
        for(i=1;i<=G;i++) {
            g=groups[i]
            if(examples[g,m,t]) {
                nd++; ne+=examples[g,m,t]
                error_sum+=errors[g,m,t]/examples[g,m,t]
            }
        }
        print m,targets[t],ne,nd,(nd?error_sum/nd:"-") > "accuracy.tsv"
    }
}
