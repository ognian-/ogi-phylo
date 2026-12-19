# GNU awk. Offline support diagnostics only. Inputs in order are the
# R15 history, a checked proof and selected binary words from
# its checkpoint. Coordinates in HISTORY.tsv are zero based. Recipe sites
# in both discovery.bin and proof.txt are one based.
function fail(msg){ broken=1; print "support audit failed",msg >"/dev/stderr";exit 1 }
function field(name,    i,prefix){
    prefix=name "="
    for(i=3;i<=NF;i++)if(index($i,prefix)==1)return substr($i,length(prefix)+1)
    fail("missing " name)
}
function canonical(s,   a,n,i,ans){
    n=split(s,a,",")
    asort(a,a,"@val_num_asc")
    ans=a[1]
    for(i=2;i<=n;i++)ans=ans "," a[i]
    return ans
}
function record(id,kind,s){
    s=kind ":" canonical(s)
    if((s in target) || (id in ids))fail("duplicate target")
    target[s]=id
    ids[id]=s
}
function word(   ok){
    ok=(getline)
    if(ok!=1 || NF!=1 || $1!~/^[0-9]+$/)fail("bad checkpoint stream")
    return $1
}
function shape(s,t,   n,j,p,a,sig){
    n=split(s,a,",")
    if(t!=4 || n!=6)return ""
    for(j=t+1;j<=n;j++){
        split(a[j],p,":")
        if(p[2]!=1)return ""
        sig=sig (j==t+1?"":",") p[1]
    }
    return target["4:" canonical(sig)]
}
function bank(   i,j,n,k,x,id,sites,terms,r,d,w,seen,tip,col,total,labs,inputs){
    if(NF!=8 || $1!="state")fail("missing state header")
    np=$2;nl=$3;nc=$4;ni=$5;ns=$6;keep=$7;keys=$8
    total=np+nc
    if(keep && keep!=total)fail("mask length")
    for(i=0;i<np;i++){
        k=word();x=word();n=word()
        if(k>13 || n>nl)fail("primitive")
        labs+=n
        terms=""
        for(j=0;j<n;j++){
            col=word();tip=word()
            if(k==4)terms=terms (j?",":"") col ":" tip
        }
        if(k==4){
            id=shape(terms,x)
            q[i]=1; ++nq
        }else id=map[k,x]
        if(length(id)){
            which[i]=id
            present[id]=1
        }
    }
    for(i=0;i<nc;i++){
        d=word();n=word()
        if(d<1 || n>ni)fail("cut")
        inputs+=n
        for(j=0;j<n;j++){
            r=word();w=word()
            if(r>=np+i || w<1)fail("cut parent")
        }
    }
    if(labs!=nl || inputs!=ni)fail("extent mismatch")
    for(i=0;i<ns;i++){
        r=word();w=word();d=word()
        if(r>=total || d<1)fail("selection")
        if(w>0){
            if(r in which)selected[which[r]]=1
            if(r in q)++qselected
        }
    }
    for(i=0;i<keep;i++){
        x=word()
        if(x>1)fail("mask")
        if(x && i in which)mask[which[i]]=1
        if(x && i in q)++qmask
    }
    for(i=0;i<keys;i++){
        r=word();x=word()
        if(r>=total || seen[r]++)fail("basis")
        if(r in which)basic[which[r]]=1
        if(r in q)++qbasic
    }
    loaded=1
}
BEGIN{
    OFS="\t"
    split("p258 p2820 p6572 p229 p3982 p4440 p267 p2829 p3422 p4019 p4368 p19161 new",order," ")
    for(i=1;i<=12;i++)look[order[i]]=1
    record("new",4,"432,560")
}
ARGIND==1 {
    if($1!="R" || $2!=-1 || !($4 in look))next
    if($3!=0 || $8!=1)fail("unexpected historical row")
    n=split($9,coords,",")
    sig=""
    for(j=1;j<=n;j++){
        split(coords[j],pair,":")
        if(pair[2]!=1)fail("historical factor")
        sig=sig (j==1?"":",") (pair[1]+1)
    }
    record($4,$5,sig)
    if($5==1){
        # The historical clause joins two 12-site blocks in HISTORY
        # order. Require the same partition and block lower bounds.
        if($4!="p6572" || n!=24)fail("unexpected clause")
        split(sig,clause,",")
        for(j=1;j<=24;j++){
            half=(j>12)
            part[half]=part[half] ((j%12==1)?"":",") clause[j]
        }
        floor[canonical(part[0])]=38
        floor[canonical(part[1])]=13
    }
    rhs[$4]=$7
    next
}
ARGIND==2 && $1=="topology_certify_structural_block" {
    low[field("ordinal")]=field("lower")
    next
}
ARGIND==2 && $1=="topology_certify_structural_site" {
    b=field("block")
    blocks[b]=blocks[b] (blocks[b]?",":"") field("site")
    next
}
ARGIND==2 && $1=="topology_certify_structural_clause" {
    if(field("left_debit")==1 && field("right_debit")==1){
        l=field("left"); r=field("right")
        if(low[l]==floor[canonical(blocks[l])] && low[r]==floor[canonical(blocks[r])])
            map[1,field("ordinal")]=target["1:" canonical(blocks[l] "," blocks[r])]
    }
    next
}
ARGIND==2 && $1=="topology_certify_weight_row" {
    r=field("ordinal")
    left=field("count")
    debit=field("numerator")
    eligible=(field("denominator")==1 && (left==12 || left==24))
    sig=""
    next
}
ARGIND==2 && $1=="topology_certify_weight_site" {
    if(--left<0)fail("weight length")
    if(eligible){
        if(field("numerator")!=1 || field("denominator")!=1)eligible=0
        sig=sig (sig?",":"") field("site")
        if(eligible && !left){
            id=target["0:" canonical(sig)]
            if(length(id) && rhs[id]==debit)map[0,r]=id
        }
    }
    next
}
ARGIND==2 && $1=="topology_certify_hybrid" && field("n")>0 {
    k=field("kind")
    x=field("index")
    if(k=="q"){
        ++paidq
        id=shape(field("terms"),x)
    }else if(k=="w" || k=="c")id=map[k=="w"?0:1,x]
    else next
    if(length(id))paid[id]=1
    next
}
ARGIND==3 {if(loaded)fail("extra checkpoint words");bank();next}
END{
    if(broken)exit 1
    if(!loaded || length(ids)!=13)fail("incomplete")
    for(i=1;i<=13;i++){
        id=order[i]
        if(!(id in ids))fail("missing target " id)
        print arm,id,(i<=7?"drop":i<=12?"take":"new"),present[id]+0,keep?mask[id]+0:"-",basic[id]+0,selected[id]+0,paid[id]+0
    }
    print arm,"q","all",nq+0,keep?qmask+0:"-",qbasic+0,qselected+0,paidq+0
}
