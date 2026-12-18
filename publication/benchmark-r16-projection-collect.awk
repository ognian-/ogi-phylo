# The CLI writes a single compact JSON record with top-level counters
# before discovery and distinct, scalar paid and widths subobjects.
function check(ok, why) { if (!ok) {print name, why > "/dev/stderr"; exit 1} }
function val(s,key,parts) {
    check(match(s,"\"" key "\":(\"[^\"]*\"|[^,}]+)",parts),"missing " key)
    gsub(/"/,"",parts[1])
    return parts[1]
}
function group(s,key,parts) {
    check(match(s,"\"" key "\":({[^}]*})",parts),"missing " key)
    return parts[1]
}
function numbers(s,key,parts,a,i,n) {
    check(match(s,"\"" key "\":\\[([0-9,]+)\\]",parts),"missing " key)
    check(split(parts[1],a,",")==6,"width vector")
    for (i=1;i<=5;i++) n+=a[i]
    return n OFS a[6] OFS parts[1]
}
function emit(s,fields,  n,a,i,line) {
    n=split(fields,a," ")
    for(i=1;i<=n;i++) line=line OFS val(s,a[i])
    return line
}
function titles(fields) { gsub(" ",OFS,fields); return OFS fields }
BEGIN { OFS="\t"; file=out "/R16-projections"; first=(name=="held-paid") }
ARGIND==1 { j=$0; next }
ARGIND==2 { replay=$0; next }
ARGIND==3 {
    for(i=3;i<=NF;i++){split($i,v,"="); h[v[1]]=v[2]}
    check(val(j,"prior_proof_sha256")==prior && val(j,"proof_sha256")==sha,"proof identity")
    check(val(j,"work")<=cap && val(j,"verify_work")<=120000000000,"work cap")
    check(val(j,"verified")=="true" && val(replay,"status")=="verified","verification")
    count=split("proof_version lower_bound upper_bound observations_sha256 reference_sha256 source_sha256 proof_sha256",keys," ")
    for(i=1;i<=count;i++) check(val(j,keys[i])==val(replay,keys[i]),"independent replay " keys[i])
    check(val(j,"lower_bound")==h["lower_bound"] && val(j,"upper_bound")==629,"d10 bounds")
    check(val(j,"source_sha256")=="8119df47786d2768eb7de5e3050143c7f0d42d65d01a3340a751ec418658ef2e","d10 source")
    fields="starter_lower lower_bound proof_version work verify_work restored state_skipped state_rows solves passes branch_work last_pack_n last_pack_d"
    if(first) print "arm","cap" titles(fields),"receipt_hybrid_n","receipt_hybrid_d","total_work","r15_replay_work","prior_sha256","proof_sha256","state_sha256" > (file ".tsv")
    print name,cap emit(j,fields),h["hybrid_numerator"]+0,h["hybrid_denominator"]+0,val(j,"work")+val(j,"verify_work"),val(replay,"work"),prior,sha,checkpoint >> (file ".tsv")
    if(name ~ /-(paid|reprice)$/) {
        p=group(j,"paid")
        check(val(p,"attempted")=="true" && val(p,"opened")=="true","closure")
        if(val(p,"promoted")=="true") {
            check(val(p,"verified")=="true" && val(p,"after_lower")==val(j,"lower_bound"),"promotion")
            check(val(j,"branch_work")==0 && val(j,"solves")==0,"unexpected split or fit")
        }
        fields="rows payments references supports charts caps offers accepted rejected before_n before_d before_lower after_n after_d after_lower promoted decode_work closure_work chart_work validation_work verify_work work"
        if(first) print "arm" titles(fields) > (file "-paid.tsv")
        print name emit(p,fields) >> (file "-paid.tsv")
    } else if(name !~ /-ordinary$/) {
        w=group(j,"widths")
        check(val(w,"staggered")==((name~/-(stagger|tail|explore|r64|r80)$/)?"true":"false"),"policy")
        check(val(j,"branch_work")==0 && val(j,"restored")=="true","growth restore")
        start=name~/-r80/?64:name~/-r64/?48:name~/-explore/?32:name~/-tail/?16:0
        check(val(j,"start_pass")==start && val(j,"passes")==((start || name~/-long/)?16:3),"wrong horizon")
        fields="calls work checked_all offered_all kept_all"
        if(name=="compact-new-fixed") print "arm" titles(fields),"checked27_31","checked32","checked27to32","offered27_31","offered32","offered27to32","kept27_31","kept32","kept27to32" > (file "-widths.tsv")
        print name emit(w,fields),numbers(w,"checked"),numbers(w,"offered"),numbers(w,"kept") >> (file "-widths.tsv")
    }
    exit
}
