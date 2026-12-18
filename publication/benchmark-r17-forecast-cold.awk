# Post-hoc physical overlap. Supply the R16 timing table, R17 ingredients,
# three preceding/target banks and the two emitted 618 proofs, in that order.
# Optionally append two extension support tables and the 619 receipt.
function must(test){if(!test){bad=1;print "unexpected d10 layout",FILENAME,FNR > "/dev/stderr";exit 1}}
function count_common(a,b, key,n){n=0;for(key in a) n+=(key in b);return n}
function compare(label,keys){
    print label,length(keys),count_common(keys,before[3]),count_common(keys,continued),count_common(keys,paid[3]),count_common(keys,dormant[3]),count_common(keys,critical[3]) > extension
}
function parse(i,v){split($i,v,"=");return v[2]+0}
BEGIN{OFS="\t"; d=1e8}
ARGIND==1{if($4==1)trigger[$13]=1;next}
ARGIND==2{
   if($1=="R16" && $2=="repeat-stagger-48"){old[$3]=1;if($9)decisive[$3]=1}
   next
}
ARGIND==3{before[1][$1]=$3;prior[1][$1]=$5;next}
ARGIND==4{before[2][$1]=$3;prior[2][$1]=$5;next}
ARGIND==5{bank[$1]=1;next}
ARGIND==8{before[3][$1]=$4;prior[3][$1]=$3;next}
ARGIND==9{continued[$1]=1;next}
FNR==1{
    p=ARGIND==10?3:ARGIND-5
    must(p==1||p==2||p==3)
    delete sites
    delete h
    for(i=3;i<=NF;i++){split($i,v,"=");h[v[1]]=v[2]}
    bound[p]=618+(p==3)
    must(h["proof_version"]==5 && h["lower_bound"]==bound[p] && h["hybrid_prime"]==0 && h["hybrid_extra_numerator"]==0)
    must(h["site_coordinate_base"]==1 && h["sites"]==667 && h["hybrid_denominator"]>0)
    if(p==1){obs=h["observations_sha256"];ref=h["reference_sha256"]}
    must(h["observations_sha256"]==obs && h["reference_sha256"]==ref)
    must(d%h["hybrid_denominator"]==0)
    charge[p]=h["hybrid_numerator"]*(d/h["hybrid_denominator"])
    must((bound[p]-1)*d<charge[p] && charge[p]<=bound[p]*d)
    next
}
$1=="topology_certify_weight_row"{
   id=parse(3)
   ok=(parse(5)==0 && parse(4)>=2 && parse(4)<=32 && parse(10)>0 && parse(9)>0 && parse(9)%parse(10)==0)
   next
}
$1=="topology_certify_weight_site"{
   if(ok){
      must(parse(3)==id)
      if(parse(6)!=parse(7)){ok=0;delete sites[id]}
      else sites[id]=sites[id] (parse(4)?",":"") parse(5)
   }
   next
}
$1=="topology_certify_hybrid" && ($4=="kind=t" || $4=="kind=r"){
   delete ids
   delete keys
   sub(/^terms=/,"",$8)
   m=split($8,v,",")
   for(i=1;i<=m;i++){split(v[i],z,":");ids[z[1]]=ids[z[2]]=1}
   must(length(ids)==m+1 && m==($4=="kind=t"?2:1))
   k=0
   for(id in ids) {must(id in sites);keys[++k]=sites[id]}
   asort(keys)
   group=keys[1] "|" keys[2] (m==2?"|"keys[3]:"")
   allrows[p][group]=1
   for(i=1;i<=k;i++) allkeys[p][keys[i]]=1
   if(!parse(6)) next
   must(d%parse(7)==0)
   bonus=parse(5)*parse(6)*(d/parse(7))
   must(bonus>0)
   amt[p]+=bonus
   direct[p][group]=1
   involved=0
   delete seen
   for(i=1;i<=k;i++){
      s=keys[i]
      if(seen[s]++)continue
      paid[p][s]=1
      if((s in before[p]) && !before[p][s]){
          dormant[p][s]=1
          affected[p][s]+=bonus
          involved=1
      }
   }
   if(involved){links[p]++;cost[p]+=bonus}
}
END{
    if(bad) exit 1
    limit=p
    must((limit==2||limit==3) && length(trigger)==6 && length(old)==16 && length(decisive)==11)
    must(count_common(old,dormant[1])==16 && length(dormant[1])==16 && cost[1]==84084782)
    must(count_common(before[2],bank)==length(before[2]))
    must(count_common(paid[2],bank)==length(paid[2]))
    print "cohort","size","step6_bank","step7_bank","step7_interactions","step7_paid_interactions"
    print "r16_pass32",length(before[1]),count_common(before[1],before[2]),count_common(before[1],bank),count_common(before[1],allkeys[2]),count_common(before[1],paid[2])
    print "r16_trigger",length(trigger),count_common(trigger,before[2]),count_common(trigger,bank),count_common(trigger,allkeys[2]),count_common(trigger,paid[2])
    print "r16_dormant",length(old),count_common(old,before[2]),count_common(old,bank),count_common(old,allkeys[2]),count_common(old,paid[2])
    print "r16_decisive",length(decisive),count_common(decisive,before[2]),count_common(decisive,bank),count_common(decisive,allkeys[2]),count_common(decisive,paid[2])
    print "r16_direct_operands",length(paid[1]),count_common(paid[1],before[2]),count_common(paid[1],bank),count_common(paid[1],allkeys[2]),count_common(paid[1],paid[2])
    print "r16_direct_groups",length(direct[1]),"-","-",count_common(direct[1],allrows[2]),count_common(direct[1],direct[2])
    print "receipt","prior_supports","direct_operands","direct_groups","charge_n","bonus_n","dormant","dormant_rows","dormant_bonus_n","individually_decisive","denominator","prior_participants","decisive_prior_participants" > metrics
    for(p=1;p<=limit;p++){
       n=u=both=0
       for(s in affected[p]){
          n+=(key=(affected[p][s]>=charge[p]-(bound[p]-1)*d))
          if(key)critical[p][s]=1
          if(prior[p][s]){u++;both+=key}
       }
       print (p==1?"R16":p==2?"R17":"R17-extension"),length(before[p]),length(paid[p]),length(direct[p]),charge[p],amt[p],length(dormant[p]),links[p]+0,cost[p]+0,n,d,u,both > metrics
    }
    if(limit==3){
       must(extension!="" && count_common(bank,before[3])==length(bank))
       must(count_common(before[3],continued)==length(before[3]))
       must(count_common(paid[3],continued)==length(paid[3]))
       print "cohort","size","pass64_bank","pass80_bank","paid619","dormant619","decisive619" > extension
       compare("pass64",before[3])
       compare("pass80",continued)
       compare("r16_direct_operands",paid[1])
       compare("r16_trigger",trigger)
       compare("r16_dormant",dormant[1])
       compare("r16_decisive",critical[1])
       compare("r17_step7_bank",bank)
       compare("r17_direct_operands",paid[2])
       compare("r17_dormant",dormant[2])
       compare("r17_decisive",critical[2])
       print "r17_direct_groups",length(direct[2]),"-","-",count_common(direct[2],direct[3]),"-","-" > extension
    }
}
