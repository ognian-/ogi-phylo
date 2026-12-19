# GNU awk. Arguments: R20 targets, comparison budgets, public defaults,
# launch identities and audited run rows. Set -v mode=public or comparison.
# The strict score requires both endpoints in each replayed solution.
BEGIN {FS=OFS="\t"; OFMT=CONVFMT="%.17g"}
function bad(why) {print "release: " why >"/dev/stderr"; invalid=1; exit 1}
function affinity(list,    n,j,k,x,span,count){
    n=split(list,x,",")
    for(j=1;j<=n;++j){
        k=split(x[j],span,"-")
        count += k==1 ? 1 : span[2]-span[1]+1
    }
    return count
}
function note(group,metric,value,    k) {
    if (value=="-") return
    k=group SUBSEP metric
    if (!n[k] || value+0<lo[k]) lo[k]=value+0
    if (!n[k] || value+0>hi[k]) hi[k]=value+0
    ++n[k]
}
function range(group,metric,    k) {
    k=group SUBSEP metric
    return (n[k] ? lo[k] OFS hi[k] : "-" OFS "-")
}
function pass(c,v) {return count[c] ? (v==count[c] ? "PASS" : "FAIL") : "MISSING"}
function pairing(c) {
    if(count[c]==0)return "MISSING"
    if(count[c]==1)return "SINGLE"
    if(count[c]>2)return "EXTRA"
    if(panels[c,"cold"]!=1 || panels[c,"repeat"]!=1)return "SAME_PANEL"
    if(settings[c]!=1)return "MISMATCH"
    return off_schedule[c] ? "OFF_BUDGET" : "MATCH"
}
FILENAME==ARGV[1] {
    if(FNR==1)next
    if(NF!=10 || $1 !~ /^d([1-9]|10)$/ || $1 in target)bad("bad or duplicate target")
    cases[++nc]=$1
    source[$1]=$3; obs[$1]=$9; ref[$1]=$10
    split($2,path,"/"); original[$1]=path[length(path)]
    target[$1]=$6; lower[$1]=$7; native[$1]=$8
    settings[$1]=count[$1]=verified[$1]=closed[$1]=0
    tree[$1]=bound[$1]=native_hits[$1]=together[$1]=0
    next
}
ARGIND==2 {
    if(FNR==1){
        if($1!="case"||$2!="cpus"||$8!="seed"||NF!=8)bad("wrong budget schema")
        next
    }
    if(NF!=8 || !($1 in target) || $1 in budget)bad("bad or duplicate budget")
    mask[$1]=$2
    budget[$1]=$2 OFS $3 OFS $4 OFS $5 OFS $6 OFS $7 OFS $8
    next
}
ARGIND==3 {
    if(FNR==1){
        if($0!="seconds\tthreads\tmemory_mib\twork\tverify_work\tseed")bad("wrong public defaults header")
        next
    }
    if(FNR!=2 || NF!=6)bad("expected a single set of defaults")
    defaults=$0
    if(mode=="public")for(c in mask)budget[c]=mask[c] OFS defaults
    next
}
ARGIND==4 {
    if(FNR==1){
        if($0!="case\ttrial\tmode\tpanel\tfounder_sha256\tfounder_name")bad("wrong launch header")
        next
    }
    if(NF!=6 || !($1 in target) || $2 in which || $3!=mode ||
       ($4!="cold" && $4!="repeat") || $5!=source[$1] ||
       $6!=($4=="cold" ? original[$1] : $2 ".pb"))bad("bad or duplicate launch " $2)
    which[$2]=$1
    ++panels[$1,$4]
    next
}
FNR==1 {
    for(j=1;j<=NF;j++) col[$j]=j
    width=NF
    if($1!="case"||$15!="status"||$26!="both"||$60!="seed"||width!=60)bad("wrong launch schema")
    next
}
{
    c=$1
    if(NF!=width || !(c in target) || seen[$2]++)bad("malformed, duplicated or unknown run " $2)
    if(which[$2]!=c || $54!=source[c] || $55!=obs[c] || $56!=ref[c])bad("wrong founder or identity " $2)
    if($12!=target[c]||$13!=lower[c]||$14!=native[c])bad("different performance target")
    if(($9 OFS $4 OFS $5 OFS $6 OFS $7 OFS $8 OFS $60)!=budget[c])off_schedule[c]=1
    if(!bins[$3]++)++binaries
    ++count[c]; ++attempts
    spec=$3 OFS $4 OFS $5 OFS $6 OFS $7 OFS $8 OFS affinity($9)
    # Keep seed and CPU IDs as text so even adjacent large 64-bit seeds
    # and equal-sized, disjoint affinity masks are separate groups.
    g=c OFS spec OFS $9 OFS $60
    if(!trials[g]++){
        groups[++ng]=g; ++settings[c]
        prefix[g]=c OFS spec
        suffix[g]=$9 OFS $60
    }
    ok=($15=="bounded" || $15=="optimal")
    if(ok){
        if($16!~/^[0-9]+$/ || $17!~/^[0-9]+$/ || $18!~/^[0-9]+$/ || $19!~/^[0-9]+$/ ||
           $17>$16 || $18>$19 || $19>$16 || $20!=$19-$18 || ($15=="optimal")!=($18==$19) ||
           $40!=($15=="optimal"?0:3) || $47!=0 ||
           $23!=($16<=target[c]?"PASS":"FAIL") || $24!=($18>=lower[c]?"PASS":"FAIL") ||
           $25!=($18>=native[c]?"PASS":"FAIL") || $26!=($23=="PASS"&&$24=="PASS"?"PASS":"FAIL"))
            bad("inconsistent endpoint verdict " $2)
        ++verified[c]; ++valid[g]; ++verified_count
        tree[c]+=($23=="PASS"); bound[c]+=($24=="PASS")
        native_hits[c]+=($25=="PASS")
        together[c]+=($26=="PASS")
        if($15=="optimal")++closed[c]
        if($26=="PASS")++passed[g]
        if(!trees[g,$(col["witness_sha256"])]++)++tree_kinds[g]
        if(!proofs[g,$(col["proof_sha256"]),$(col["evidence_sha256"])]++)++proof_kinds[g]
        note(c,"tree",$16); note(c,"lower",$18)
        note(g,"tree",$16); note(g,"lower",$18)
        note(g,"upper",$19); note(g,"gap",$20)
    }
    for(j=1;j<=6;j++){
        metric=(j==1 ? "solve_wall_ns" : j==2 ? "replay_wall_ns" : j==3 ? "solve_rss_kib" : j==4 ? "replay_rss_kib" : j==5 ? "work" : "verify_work")
        note(g,metric,$(col[metric]))
    }
    if($(col["work"])!="-") {
        ++metered
        work+=$(col["work"]); check+=$(col["verify_work"])
    }
    sw+=$(col["solve_wall_ns"]); rw+=$(col["replay_wall_ns"])
    su+=$(col["solve_user_us"])+$(col["solve_system_us"])
    ru+=$(col["replay_user_us"])+$(col["replay_system_us"])
    if($(col["replay_rc"])!="-")++replays
    if($(col["solve_wall_ns"])>1000000000*$4)++late
}
END {
    if(invalid)exit 1
    if(mode!="public" && mode!="comparison")bad("unknown mode")
    if(ARGIND!=5 || !attempts || nc!=10 || length(budget)!=nc || !length(defaults) ||
       length(which)!=attempts)bad("missing runs, budgets, launches or targets")
    print "case","tree_target","lower_target","native_target","attempts","verified","optimal","tree_min","tree_max","lower_min","lower_max","tree_hits","lower_hits","native_hits","both_hits","tree_gate","lower_gate","native_gate","both","failed","settings","pairing","strict" >"gates.tsv"
    for(i=1;i<=nc;i++){
        c=cases[i]
        if(count[c])++present
        pair=pairing(c)
        if(pair=="MATCH")++matched
        if(pair=="SINGLE"||pair=="MISSING")++short
        if(pair=="EXTRA"||pair=="MISMATCH"||pair=="OFF_BUDGET"||pair=="SAME_PANEL")++unmatched
        success=(pair=="MATCH" && verified[c]==2 && together[c]==2)
        if(success)++qualified
        if(pass(c,tree[c])=="PASS")++trees_passed
        if(pass(c,bound[c])=="PASS")++bounds_passed
        if(pass(c,native_hits[c])=="PASS")++native_passed
        if(pass(c,together[c])=="PASS")++all_passed
        print c,target[c],lower[c],native[c],count[c],verified[c],closed[c],range(c,"tree"),range(c,"lower"),tree[c],bound[c],native_hits[c],together[c],pass(c,tree[c]),pass(c,bound[c]),pass(c,native_hits[c]),pass(c,together[c]),count[c]-verified[c],settings[c],pair,(success?"PASS":"FAIL") >"gates.tsv"
    }
    print "case","binary_sha256","seconds","threads","memory_mib","work_limit","verify_limit","affinity_size","attempts","verified","both_hits","witness_hashes","proof_pairs","tree_min","tree_max","lower_min","lower_max","upper_min","upper_max","gap_min","gap_max","work_min","work_max","verify_work_min","verify_work_max","solve_wall_ns_min","solve_wall_ns_max","replay_wall_ns_min","replay_wall_ns_max","solve_rss_kib_min","solve_rss_kib_max","replay_rss_kib_min","replay_rss_kib_max","cpus","seed","failed" >"variation.tsv"
    for(i=1;i<=ng;i++){
        g=groups[i]
        print prefix[g],trials[g],valid[g]+0,passed[g]+0,tree_kinds[g]+0,proof_kinds[g]+0,range(g,"tree"),range(g,"lower"),range(g,"upper"),range(g,"gap"),range(g,"work"),range(g,"verify_work"),range(g,"solve_wall_ns"),range(g,"replay_wall_ns"),range(g,"solve_rss_kib"),range(g,"replay_rss_kib"),suffix[g],trials[g]-valid[g] >"variation.tsv"
    }
    status=(binaries!=1 ? "MIXED" : unmatched ? "UNMATCHED" : short ? "INCOMPLETE" : qualified==nc ? "PASS" : "FAIL")
    print "suite","cases","attempts","verified","binaries","tree_cases","lower_cases","native_cases","both_cases","replays","metered","known_work","known_verify_work","solve_wall_ns_sum","replay_wall_ns_sum","solve_cpu_us","replay_cpu_us","solve_wall_over_seconds","failed","paired_cases","qualified_cases","mode" >"summary.tsv"
    print status,present,attempts,verified_count+0,binaries,trees_passed+0,bounds_passed+0,native_passed+0,all_passed+0,replays+0,metered+0,work+0,check+0,sw+0,rw+0,su+0,ru+0,late+0,attempts-verified_count,matched+0,qualified+0,mode >"summary.tsv"
}
