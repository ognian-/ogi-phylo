# Read-only diagnostic, scoped to unit projections in d10 L3DISC01/02.
# The receipt can append weights beyond the checkpoint's immutable prefix.
function number(i,a) {split($i,a,"="); return a[2]+0}
function require(ok) { if(!ok){bad=1;print "unexpected d10 operand layout",ARGV[1],FNR > "/dev/stderr";exit 1} }
function word() { require(pos<stop); return data[pos++] }
ARGIND==1 {
    if($1=="topology_certify_weight_row"){
        id=number(3); n=number(4)
        if(number(5)==0 && n>=2 && n<=32 && number(9)>0 && number(10)>0 && number(9)%number(10)==0)
            width[id]=n
        weights++
    } else if($1=="topology_certify_weight_site") {
        id=number(3)
        if(id in width) {
            if(number(6)!=number(7)) delete width[id]
            else support[id]=support[id] (number(4)?",":"") number(5)
        }
    }
    next
}
ARGIND==2 && (FNR<=37 || FNR<=stop) {
    data[FNR-1]=$1+0
    if(FNR==37) {
        require(data[13]==297 && data[14]==667 && data[16]==375)
        base=data[17]; np=data[25]; nc=data[27]; ns=data[29]
        require(base<=weights && base>0)
        stop=37+3*np+2*data[26]+2*nc+2*data[28]+3*ns
    }
}
END {
    if(bad) exit 1
    require(FNR>stop && stop>37)
    for(id in width) if(id+0>=base) delete width[id]
    pos=37
    for(i=0;i<np;i++){
        kind=word(); index_id=word(); n=word()
        if(kind>=5 && kind<=7){
            require(n>=2 && n<=32)
            id=base+i; width[id]=n; support[id]=""; last=0
            for(k=0;k<n;k++){
                site=word()
                require(site>last && site<=667 && word()==1)
                support[id]=support[id] (k?",":"") site
                last=site
            }
            row[i][id]=1
        } else if(kind==8 || kind==9){
            require(n==kind-7)
            for(k=0;k<n;k++){
                a=word(); b=word()
                require(a<base+i && b<base+i)
                row[i][a]=row[i][b]=1
                participant[a]=participant[b]=1
            }
        } else {
            if(kind==0) {require(index_id<base); row[i][index_id]=1}
            pos+=2*n
        }
    }
    for(i=0;i<nc;i++){
        divisor=word(); n=word()
        for(k=0;k<n;k++){
            a=word(); multiplier=word()
            require(a<np)
            deps[np+i][a]=1
        }
    }
    for(i=0;i<ns;i++){
        a=word(); numerator=word(); denominator=word()
        require(a<np+nc && numerator && denominator)
        selected[a]=1
        if(a>=np) for(b in deps[a])selected[b]=1
    }
    require(pos==stop)
    for(i in selected) if(i+0<np && i in row) for(id in row[i]) paid[id]=1
    for(id in width){
        key=support[id]
        require(split(key,pieces,",")==width[id])
        size[key]=width[id]
        if(id in participant) used[key]=1
        if(id in paid) active[key]=1
    }
    for(key in size) print key,size[key],used[key]+0,active[key]+0
}
