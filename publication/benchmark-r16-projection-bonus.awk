# A fixed-load counterfactual for the d10 v5 receipts. Keep each original
# interaction available to cuts. Transfer its direct mass to independent
# payments of all operands. Their summed coefficients, including repeated
# sites, are identical. Only the direct nullity bonus disappears.
function number(i,a) {split($i,a,"="); return a[2]+0}
function require(ok) { if(!ok){bad=1;print "unexpected d10 payment layout",ARGV[3],FNR > "/dev/stderr";exit 1} }
function gcd(a,b,r) {while(b){r=a%b; a=b; b=r};return a}
function put(key,value){require(sub(" " key "=[0-9]+"," " key "=" sprintf("%.0f",value),header)==1)}
BEGIN { scale=100000000; OFS=" "; delete mass; delete touched; largest_row=-1 }
ARGIND==1 { parent[$1]=1; next }
ARGIND==2 { sibling[$1]=1; next }
ARGIND==3 && FNR==1 {
    header=$0
    for(i=3;i<=NF;i++){split($i,p,"="); h[p[1]]=p[2]+0}
    require(h["proof_version"]==5 && h["hybrid_prime"]==0 && h["hybrid_extra_numerator"]==0)
    require(h["upper_bound"]==629 && h["hybrid_denominator"]>0 && scale%h["hybrid_denominator"]==0)
    total=h["hybrid_numerator"]*(scale/h["hybrid_denominator"])
    require(total<1e11)
    next
}
$1=="topology_certify_weight_row" {
    id=number(3)
    if(number(5)==0 && number(4)>=27 && number(4)<=31) width[id]=number(4)
}
$1=="topology_certify_weight_site" {
    id=number(3)
    if(id in width){
        require(number(6)==number(7))
        support[id]=support[id] (number(4)?",":"") number(5)
    }
}
$1=="topology_certify_hybrid" {
    ord=number(3); n=number(6); d=number(7)
    require(ord==num_rows++ && d>0 && scale%d==0)
    if($4=="kind=g"){
        cuts[ncuts++]=$0
        next
    }
    require(!ncuts)
    if(n && (only=="" || ord==only) && ($4=="kind=t" || $4=="kind=r")){
        delete ids
        sub(/^terms=/,"",$8)
        m=split($8,terms,",")
        for(i=1;i<=m;i++){
            require(split(terms[i],p,":")==2)
            ids[p[1]]=ids[p[2]]=1
        }
        $8="terms=" $8
        require(length(ids)==m+1 && m==($4=="kind=r"?1:2))
        remove=0
        for(id in ids) if(id in width) {
            key=support[id]
            require(split(key,pieces,",")==width[id])
            if(!(key in parent) && !(key in sibling)){
                touched[key]=1
                remove=1
            }
        }
        if(remove){
            pairs+=m==1
            triples+=m==2
            units=n*(scale/d)
            require(units<=scale && number(5)>0 && number(5)<298)
            delta=number(5)*units
            removed+=delta
            if(list!="") print ord > list
            if(delta>largest){largest=delta; largest_row=ord}
            if(total-delta<=(h["lower_bound"]-1)*scale)single++
            for(id in ids) mass[id]+=units
            $6="n=0"; $7="d=1"
        }
    }
}
$1=="topology_certify_end" {last=$0;next}
{ lines[++count]=$0 }
END{
    if(bad) exit 1
    require(last && num_rows==h["hybrid_rows"] && ncuts>0)
    require(only=="" || pairs+triples==1)
    remaining=total-removed
    require(remaining>h["hybrid_prior"]*scale)
    bound=int((remaining+scale-1)/scale)
    g=gcd(remaining,scale)
    put("hybrid_numerator",remaining/g)
    put("hybrid_denominator",scale/g)
    put("hybrid_rows",num_rows+length(mass))
    put("hybrid_lower",bound)
    put("lower_bound",bound)
    put("gap",629-bound)
    print header > candidate
    for(i=1;i<=count;i++)print lines[i] > candidate
    ord=num_rows-ncuts
    for(id=0;id<h["weight_rows"];id++) if(id in mass)
        printf "topology_certify_hybrid S ordinal=%d kind=w index=%d n=%.0f d=%.0f\n", ord++,id,mass[id],scale > candidate
    for(i=0;i<ncuts;i++){
        sub(/ordinal=[0-9]+/,"ordinal=" ord++,cuts[i])
        print cuts[i] > candidate
    }
    require(ord==num_rows+length(mass))
    print last > candidate
    close(candidate)
    OFS="\t"
    print length(touched),pairs+0,triples+0,length(mass),total,removed+0,remaining,scale,h["lower_bound"],bound,largest_row,largest+0,single+0
}
