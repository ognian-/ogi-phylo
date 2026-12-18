# The caller validates the whole receipt, then sends one top-level object
# per line. Native event fields are scalars plus a single parent-ID array.
function die(msg) { print arm ": " msg " at event " id >"/dev/stderr"; exit 1 }
function value(key,   token,s) {
    token="\"" key "\":"
    if (!index(row,token)) die("missing " key)
    s=substr(row,index(row,token)+length(token))
    if(substr(s,1,1)=="[") return substr(s,2,index(s,"]")-2)
    sub(/[,}].*$/,"",s)
    gsub(/^"|"$/,"",s)
    return s
}
function number(k,  s) {
    s=value(k)
    if(s!~/^[0-9]+$/) die("invalid " k)
    return s+0
}
function array_rows(payload,key,out,   marker) {
    marker="\"" key "\":["
    if (!index(payload,marker)) die("missing array " key)
    payload=substr(payload,index(payload,marker)+length(marker))
    if (!sub(/\]}$/,"",payload)) die("expected trailing array " key)
    return split(payload,out,/\},\{/)
}
function literal(name,path,total,ua) {
    print name,path,total,ua > paths
}
{ payload[NR]=$0 }
END {
    OFS="\t"
    live=(arm=="live")
    if (NR!=1+live) die("wrong object count")
    print "arm","id","round","kind","side","parents","verified","total","ua","gain","work","work_at","best_at","direct","considered","clades","retained","partitions","survived","marginal","alternatives","selection_work","wall_ns","stop","path"
    n=array_rows(payload[1],"events",items)
    if (!n) die("empty trajectory")
    for(id=0;id<n;++id) {
        row=items[id+1] "}"
        if(number("id")!=id) die("out-of-order ID")
        kind=value("kind")
        if((!id)!=(kind=="incumbent")) die("invalid incumbent")
        round=number("round")
        if(round>6 || round<previous) die("round order")
        previous=round
        parents=value("parents")
        count=split(parents,p,",")
        confirmed=value("verified")=="true"
        side=value("side")=="true"
        if((id && !count) || (!id && count)) die("bad parent count")
        for(j=1;j<=count;++j) {
            if(!(p[j] in score) || seen[id,p[j]]++) die("invalid parent")
            if(j==1 || score[p[j]]<base) base=score[p[j]]
        }
        direct="-"
        if(kind=="exchange") {
            if(arm=="single" || (arm!="all" && count>4 && confirmed)) die("invalid exchange size")
            if(number("considered")<count) die("invalid selection")
            if(live && round) {
                d=number("direct")
                if(!(d in score)) die("missing direct endpoint")
                direct=score[d]
                if(confirmed && frozen=="") {frozen=id; group=parents}
            }
        } else if(id && count!=1) die("expected a single parent")
        selection=number("selection_work")
        spent=number("work")+number("publication_work")+selection
        paid+=spent
        tree=ua=gain=path=clades=kept=partitions=retained=marginal=alternatives="-"
        if(live) {
            marginal=number("marginal_partitions")
            alternatives=number("alternative_partitions")
        }
        if(confirmed) {
            tree=number("total"); ua=number("actual_UA")
            if((!id && tree!=start) || (id && tree>base)) die("invalid score")
            if(id) gain=base-tree
            if(!id || tree<best) best=tree
            score[id]=tree
            path=value("path")
            if(path!=(id?"founder-" id ".pb":"source.pb")) die("invalid literal name")
            literal("event-" id,path,tree,ua)
            if(audited=="true") {
                clades=number("introduced_clades"); kept=number("surviving_clades")
                if(kept>clades) die("invalid clade census")
                if(live) {
                    partitions=number("introduced_partitions"); retained=number("surviving_partitions")
                    if(retained>partitions) die("invalid partition census")
                }
            }
        }
        if(index(row,"\"work_at\":") || live) {
            if(number("work_at")!=paid || number("best_at")!=best) die("bad prefix accounting")
        }
        print arm,id,round,kind,side,(count?parents:"-"),confirmed,tree,ua,gain,sprintf("%.0f",spent),sprintf("%.0f",paid),best,direct,number("considered"),clades,kept,partitions,retained,marginal,alternatives,sprintf("%.0f",selection),value("wall_ns"),value("stop"),path
    }
    if(best!=upper || paid!=work) die("endpoint or cumulative work differs")
    if(live) {
        row=payload[2]
        n=array_rows(row,"steps",items)
        expected=split(group,p,",")
        complete=value("complete")=="true"
        cost=number("work")
        if(number("work_limit")!=extra || cost>extra || number("exchange")!=frozen+0 || n>expected) die("bad ablation scope")
        print "omitted","parent_total","remaining_best","full_exchange","verified","omission_total","loss","ua","work","wall_ns","stop" > omissions
        verified=0
        for(i=1;i<=n;++i) {
            row=items[i] "}"
            parent=number("omitted")
            if(parent!=p[i]) die("omission order")
            remaining=1e9
            for(j=1;j<=expected;++j) if(i!=j && score[p[j]]<remaining) remaining=score[p[j]]
            if(remaining==1e9) die("empty omission")
            valid=value("verified")=="true"
            spent=number("work")
            extra_work+=spent
            tree=loss=ua="-"
            if(valid) {
                tree=number("total"); ua=number("actual_UA"); loss=tree-score[frozen]
                if(tree>remaining || loss<0 || value("path")!="omit-" parent ".pb") die("ablation mismatch")
                literal("omit-" parent,value("path"),tree,ua)
                ++verified
            }
            print parent,score[parent],remaining,score[frozen],valid,tree,loss,ua,sprintf("%.0f",spent),value("wall_ns"),value("stop") > omissions
        }
        if(cost!=extra_work || complete!=(expected && verified==expected)) die("inconsistent ablation accounting")
    }
    literal("winner","witness.pb",upper,actual)
}
