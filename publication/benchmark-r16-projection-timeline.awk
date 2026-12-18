# Follow every operand of the six individually replayed substitutions by
# physical support across snapshots. The 3-round pilot is a separate run.
function num(i,a){split($i,a,"=");return a[2]+0}
function require(ok){if(!ok){bad=1;print "unexpected operand in timeline",FILENAME,FNR > "/dev/stderr";exit 1}}
function show(key,i){return i>=ARGC?"?":((key in panel[i])?panel[i][key]:"-")}
ARGIND==1 { selected[$1]=1; next }
ARGIND==2 {
    if($1=="topology_certify_weight_row" && num(5)==0) width[num(3)]=num(4)
    if($1=="topology_certify_weight_site") {
        id=num(3)
        coords[id]=coords[id] (num(4)?",":"") num(5)
    }
    if($1=="topology_certify_hybrid" && num(3) in selected) {
        require($4=="kind=t" || $4=="kind=r")
        ord=num(3)
        sub(/^terms=/,"",$8)
        m=split($8,terms,",")
        for(i=1;i<=m;i++){
            require(split(terms[i],p,":")==2)
            if(i==1){row[++n]=ord; operand[n]=p[1]}
            row[++n]=ord; operand[n]=p[2]
        }
    }
    next
}
{panel[ARGIND][$1]=($3?($4?"IP":"I"):($4?"P":"S"))}
END {
    if(bad)exit 1
    OFS="\t"
    print "row","weight","width","trigger","parent","pilot3","stagger16","stagger32","stagger48","fixed48","stagger64","stagger80","sites"
    for(i=1;i<=n;i++){
        id=operand[i]; key=coords[id]
        require(key in panel[7] && split(key,parts,",")==width[id])
        trigger=width[id]>=27 && width[id]<=31 && !(key in panel[3]) && !(key in panel[8])
        if(trigger)hits[row[i]]=1
        print row[i],id,width[id],trigger,show(key,3),show(key,4),show(key,5),show(key,6),show(key,7),show(key,8),show(key,9),show(key,10),key
    }
    require(length(hits)==length(selected))
}
