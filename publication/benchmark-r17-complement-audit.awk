# GNU awk. Inputs are R15 complements/run/HISTORY.tsv, the R15 proof
# and a replayed unit improvement. All arithmetic here is exact in
# doubled units on these small integers. Only d1's particular receipt
# families and one new paid conflict pair are supported.
function fail(msg) { failed=1; print "audit: " msg > "/dev/stderr"; exit 1 }
function value(key, x) {
    for (x=2;x<=NF;x++) if(index($x,key "=")==1) return substr($x,length(key)+2)
    fail("no " key)
}
function half(n,d) {
    if((d!=1 && d!=2) || n<0 || n>d) fail("unexpected mass")
    return n*(2/d)
}
function map_row(t,i,labels, k,r) {
    k=t "|" i "|" labels
    if(aliases[k]) fail("ambiguous ordinal " k)
    if(k in recipes) return recipes[k]
    if(t==4 && ARGIND==3 && !pair && i==4 && labels~/^0:[0-9]+,0:[0-9]+,0:[0-9]+,0:[0-9]+,[1-9][0-9]*:1,[1-9][0-9]*:1$/) {
        split(labels,a,",")
        pair=a[5] "," a[6]
        r="new"
        # The old coordinates use zero-based sites. Each four-tip
        # unit pair receipt here gained a single debit, as checked
        # again below by the total mass identity and standalone replay.
        rhs[r]=divisor[r]=1
        support[r]=(a[5]+0-1) ":1," (a[6]+0-1) ":1"
        return r
    }
    fail("unknown paid primitive " k)
}
function changed(r, k,j,v) {
    if(divisor[r]!=1 || (delta[r]!=2 && delta[r]!=-2)) fail("unexpected payment change " r)
    k=split(support[r],cols,",")
    if(k<2 || k>64) fail("unexpected support width")
    for(j=1;j<=k;j++) {
        split(cols[j],v,":")
        if(v[1]>=sites || v[2]!=1) fail("unexpected touched column")
        touched[v[1]]=1
        if(delta[r]==2) {
            if(v[1] in use) fail("overlapping replacements")
            use[v[1]]=bit[r]
        } else {
            if(v[1] in freeup) fail("overlapping releases")
            freeup[v[1]]=bit[r]
        }
    }
}
BEGIN {
    kind["w"]=0; kind["c"]=1; kind["b"]=2; kind["m"]=3; kind["q"]=4; kind["g"]=14
    OFS="\t"
}
ARGIND==1 {
    if($1=="H") { sites=$6; baseline=$8 }
    if($1=="R") {
        id=$4
        if(id in rhs) fail("repeated history ordinal")
        rhs[id]=$7; divisor[id]=$8; support[id]=$9
        k=$5 "|" $6 "|" ($5==14 ? $10 : $11)
        if(k in recipes) aliases[k]=1
        recipes[k]=id
    }
    if($1=="M" && $2==1) old[$4]=half($5,$6)
    next
}
FNR==1 {
    if($1!="topology_certify" || value("hybrid_prime")!=0 || value("hybrid_denominator")!=1)
        fail("expected integral d1 packing")
    endpoint[ARGIND]=value("hybrid_numerator")+0
}
$1=="topology_certify_hybrid" {
    letter=value("kind")
    if(!(letter in kind)) fail("unknown receipt type")
    t=kind[letter]; index1=value("index"); ord=value("ordinal")
    labels=(NF>7 ? value("terms") : "-")
    if(t==14) {
        k=split(labels,refs,","); labels=""
        for(j=1;j<=k;j++) {
            split(refs[j],p,":")
            if(!((ARGIND,p[1]) in row)) fail("foreign cut input")
            labels=labels (j==1 ? "" : ",") row[ARGIND,p[1]] ":" p[2]
        }
    }
    id=map_row(t,index1,labels)
    row[ARGIND,ord]=id
    if((ARGIND,id) in payments) fail("duplicate receipt recipe")
    payments[ARGIND,id]=half(value("n"),value("d"))
}
END {
    if(failed) exit 1
    if(sites!=10649 || baseline!=4934 || !length(pair) || endpoint[2]!=10999 || endpoint[3]!=11000)
        fail("incorrect inputs")
    charge=2*baseline
    for(r in rhs) {
        if(old[r]!=payments[2,r]) fail("old slate does not match history " r)
        if(old[r]) {
            if(divisor[r] < 1 || old[r] % divisor[r]) fail("unexpected divisor")
            charge+=old[r]*rhs[r]/divisor[r]
            k=split(support[r],cols,",")
            for(j=1;j<=k;j++) {
                split(cols[j],v,":")
                load[v[1]]+=old[r]*v[2]/divisor[r]
            }
        }
        delta[r]=payments[3,r]-old[r]
        if(delta[r]) edits[r]=1
    }
    if(charge!=2*endpoint[2]) fail("opening mismatch")
    for(c in load) if(load[c]>(c+0<sites ? 2 : 0)) fail("invalid opening load " c " = " load[c])
    count=asorti(edits,names)
    if(!count || count>16) fail("unexpected change extent")
    for(i=1;i<=count;i++) {
        r=names[i]; bit[r]=lshift(1,i-1); changed(r)
    }
    # Capacity checks are exact Boolean prerequisites for unit
    # exchanges on disjoint supports. A new payment touching a
    # saturated column must be accompanied by its freeing payment.
    for(c in touched) if(use[c] && load[c]>0) {
        if(!freeup[c]) fail("no release for " c)
        needs[use[c]]=or(needs[use[c]],freeup[c])
    }
    full=lshift(1,count)-1
    best[0]=0
    for(mask=0;mask<=full;mask++) {
        q=charge; valid=1; width[mask]=0
        for(i=1;i<=count;i++) {
            r=names[i]; b=bit[r]
            if(!and(mask,b)) continue
            if(and(mask,needs[b])!=needs[b]) { valid=0; break }
            q+=delta[r]*rhs[r]; width[mask]++
        }
        if(!valid) continue
        feasible++
        equal+=q==charge
        better+=q>charge
        score[mask]=q
        if(!mask || q<charge) continue
        best[mask]=count+1
        for(subset=and(mask,mask-1);;subset=and(mask,subset-1)) {
            if((subset in best) && score[subset]<=q) {
                d=width[mask]-width[subset]
                if(best[subset]>d) d=best[subset]
                if(d<best[mask]) { best[mask]=d; prior[mask]=subset }
            }
            if(!subset) break
        }
    }
    if(score[full]!=2*endpoint[3] || best[full]>count) fail("final mismatch")
    for(mask=full;mask;mask=prior[mask]) path[++steps]=mask
    print "cube","feasible","equal","better","max_toggles","step","drops","takes","charge","pair"
    for(k=steps;k;k--) {
        mask=path[k]; change=xor(mask,prior[mask]); drops=takes=""
        for(i=1;i<=count;i++) {
            r=names[i]
            if(!and(bit[r],change)) continue
            if(delta[r]<0) drops=drops (drops ? "," : "") r
            else takes=takes (takes ? "," : "") r
        }
        print full+1,feasible,equal,better,best[full],steps+1-k,drops,takes,score[mask]/2,pair
    }
}
