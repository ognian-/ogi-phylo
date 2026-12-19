# Post hoc d10 census. First three inputs are support tables from the
# R16 decoder. Last two are the checked ordinary and bundle receipts.
function require(ok) {
    if (!ok) {bad=1; print "unexpected d10 payment",FILENAME,FNR > "/dev/stderr"; exit 1}
}
function number(i,a) {split($i,a,"="); return a[2]+0}
function shared(a,b, key,n) {for(key in a) n+=(key in b); return n+0}
BEGIN {OFS="\t"; scale=100000000}
ARGIND<=3 {
    p=ARGIND-1
    require(NF==4 && !($1 in bank[p]))
    bank[p][$1]=1
    if ($4) active[p][$1]=1
    if (!p && $3) prior[$1]=1
    next
}
FNR==1 {
    p=ARGIND-3
    delete sites
    delete header
    for(i=3;i<=NF;i++){split($i,a,"=");header[a[1]]=a[2]}
    require(header["proof_version"]==5 && header["sites"]==667 && header["site_coordinate_base"]==1)
    require(header["hybrid_prime"]==0 && header["hybrid_extra_numerator"]==0)
    den=header["hybrid_denominator"]
    require(den>0 && scale%den==0)
    charge[p]=header["hybrid_numerator"]*(scale/den)
    margin[p]=charge[p]-(header["lower_bound"]-1)*scale
    require(margin[p]>0 && margin[p]<=scale)
    next
}
$1=="topology_certify_weight_row" {
    id=number(3)
    eligible=(number(5)==0 && number(4)>=2 && number(4)<=32 && number(9)>0 && number(10)==1)
    next
}
$1=="topology_certify_weight_site" && eligible {
    require(number(3)==id)
    if(number(6)!=1 || number(7)!=1){delete sites[id]; eligible=0}
    else sites[id]=sites[id] (number(4)?",":"") number(5)
    next
}
$1=="topology_certify_hybrid" && ($4=="kind=t" || $4=="kind=r") && number(6)>0 {
    delete ids
    sub(/^terms=/,"",$8)
    m=split($8,a,",")
    for(i=1;i<=m;i++){
        require(split(a[i],z,":")==2)
        ids[z[1]]=ids[z[2]]=1
    }
    require(length(ids)==m+1 && m==($4=="kind=t"?2:1))
    require(number(7)>0 && scale%number(7)==0)
    bonus=number(5)*number(6)*(scale/number(7))
    require(bonus>0)
    hit=0
    delete keys
    for (id in ids) {
        require((id in sites) && (sites[id] in bank[p]))
        keys[sites[id]]=1
    }
    for (key in keys) {
        paid[p][key]=1
        if ((key in bank[0]) && !(key in active[0])) {
            dormant[p][key]+=bonus
            hit=1
        }
    }
    if(hit) lost[p]+=bonus
}
END {
    if(bad) exit 1
    print "arm","prior_bank","prior_active","final_bank","final_active","shared_bank","shared_active","charge_n","margin_n","direct","prior_paid","prior_dormant","prior_dormant_interacting","fresh","shared_direct","shared_dormant","dormant_bonus_n","decisive","denominator"
    for(p=1;p<=2;p++){
        q=3-p
        require(length(paid[p])>0 && shared(bank[0],bank[p])==length(bank[0]))
        n=0
        for(key in dormant[p]) n+=dormant[p][key]>=margin[p]
        old=shared(paid[p],active[0])
        fresh=length(paid[p])-old-length(dormant[p])
        print (p==1?"ordinary":"bundle"),length(bank[0]),length(active[0]),length(bank[p]),length(active[p]),\
            shared(bank[p],bank[q]),shared(active[p],active[q]),charge[p],margin[p],length(paid[p]),old,length(dormant[p]),\
            shared(dormant[p],prior),fresh,shared(paid[p],paid[q]),shared(dormant[p],dormant[q]),lost[p]+0,n,scale
    }
}
