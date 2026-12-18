# Score physical support identity only, irrespective of debit or price.
BEGIN {OFS="\t"}
ARGIND==1 {if($1=="historical"){hist[$2]=1; if($5>0) targets[$2]=1};next}
ARGIND==2 {parent[$1]=1;next}
{ a=ARGIND-3; arm[a][$1]=1; total[$1]=1; width[$1]=$2; pair[a][$1]=$3; paid[a][$1]=$4 }
END{
    if(length(hist)!=1620 || length(targets)!=92)exit 1
    if(seed=="compact-new" && rounds==3) print "parent","rounds","view","fixed","stagger","shared","fixed_only","stagger_only","fixed27_31","stagger27_31","fixed_historical","stagger_historical","fixed_paid627","stagger_paid627"
    split("all new interaction paid_closure",view," ")
    for(v=1;v<=4;v++){
        delete n; delete wide; delete hit; delete hpaid; both=0
        for(k in total){
            matches=0
            for(a=0;a<2;a++){
                if(!(k in arm[a]) || (v==2 && (k in parent)) || (v==3 && !pair[a][k]) || (v==4 && !paid[a][k]))continue
                n[a]++; matches++
                if(width[k]>=27 && width[k]<=31)wide[a]++
                if(k in hist)hit[a]++
                if(k in targets)hpaid[a]++
            }
            if(matches==2)both++
        }
        print seed,rounds,view[v],n[0],n[1],both,n[0]-both,n[1]-both,wide[0]+0,wide[1]+0,hit[0]+0,hit[1]+0,hpaid[0]+0,hpaid[1]+0
    }
}
