# The caller first validates the complete JSON with bench-json.awk.
# The native event objects contain scalar fields and one integer array.
function die(msg) { print msg " at event " id >"/dev/stderr"; exit 1 }
function value(key,   token,s) {
    token="\"" key "\":"
    if (!index(row,token)) die("missing " key)
    s=substr(row,index(row,token)+length(token))
    if(substr(s,1,1)=="[") return substr(s,2,index(s,"]")-2)
    sub(/[,}].*$/,"",s)
    gsub(/^"|"$/,"",s)
    return s
}
{ payload=payload $0 }
END {
    OFS="\t"
    sub(/^.*"events":\[/,"",payload)
    sub(/\]}$/,"",payload)
    n=split(payload,rows,/\},\{/)
    if(!n)die("empty lineage")
    for(id=0;id<n;++id) {
        row=rows[id+1] "}"
        if(value("id")!=id) die("nonsequential id")
        kind=value("kind")
        if((!id)!=(kind=="incumbent"))die("invalid incumbent")
        parents=value("parents")
        count=split(parents,p,",")
        confirmed=value("verified")=="true"
        side=value("side")=="true"
        if(id && !count)die("missing ancestry")
        for(j=1;j<=count;++j) if(!(p[j] in score)) die("unverified parent")
        if(kind=="exchange") {
            if(arm=="single" || (arm=="diverse" && count>4 && confirmed)) die("invalid exchange size")
            if(value("considered")<count)die("impossible selection")
        } else if(id && count!=1) die("expected one parent")
        spent=value("work")+value("publication_work")+value("selection_work")
        paid+=spent
        tree=new_clades=survived=path=benefit="-"
        if(confirmed) {
            tree=value("total")+0
            if(tree<0 || (id && tree>score[p[1]]))die("invalid checked price")
            if(!id && tree!=start)die("founder mismatch")
            if(id)benefit=score[p[1]]-tree
            if(!id || tree<best)best=tree
            score[id]=tree
            path=value("path")
            if(path!="source.pb" && path!="founder-" id ".pb")die("unexpected parent file")
            if(audited=="true") {
                new_clades=value("introduced_clades")
                survived=value("surviving_clades")
                if(survived+0>new_clades+0)die("impossible survival")
            }
        }
        print arm,id,value("round"),kind,side,parents,confirmed,tree,benefit,
              value("considered"),count,new_clades,survived,value("marginal_clades"),sprintf("%.0f",spent),value("wall_ns"),path
    }
    if(best!=upper || paid!=work)die("lineage price or total work differs from receipt")
}
