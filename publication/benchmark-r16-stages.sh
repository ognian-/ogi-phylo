#!/usr/bin/env bash
# Read-only diagnostic view of frontier RUN.json files, in argument order.
# Stage bounds are producer observations. Only final_lower is supplied by a
# completed, independently replayed benchmark trial. The winner describes
# the campaign certificate. A separate pilot can own the final endpoint.
# Gain is relative to the preceding completed stage or opening pilot.
# Incumbent gain counts only increases above the running best bound.
# Cumulative costs include the pilot and guidance charges from RUN.json.
set -euo pipefail
export LC_ALL=C
(( $# )) || { echo "usage: $0 RUN_DIRECTORY..." >&2; exit 1; }
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
reader=$here/bench-json.awk
[[ $(sha256sum < "$reader" | cut -d' ' -f1) == 15e17a4983cc21752bb0b0ab01e6e42234cdddf2aebd259e80874f5533cbad79 ]]
first=1
for d in "$@"; do
    root=$(realpath -e -- "$d")
    [[ -d $root && $root != *$'\t'* && $root != *$'\n'* ]] || { echo "invalid run directory: $d" >&2; exit 1; }
    # Accept both the qualification layout and a direct solve directory.
    sol=$root/solution
    if [[ -f $root/RUN.json && ! -d $sol ]]; then sol=$root; fi
    if [[ ! -e $root/request.tsv && ! -e $root/run.tsv && ! -d $sol && ! -e $root/solve.time ]]; then
        echo "not a run directory: $d" >&2; exit 1
    fi
    # Use the same JSON parser for top-level metadata, each flat campaign
    # object and optional stage files. Never read a counter from a child
    # when the corresponding parent field is absent.
    ROOT=$root SOL=$sol awk -v header="$first" -f "$reader" -f - <(printf '{}\n') <<'AWK'
function fail(reason){print root ": " reason >"/dev/stderr";exit 1}
function line(file,   s,ok){
    ok=(getline s <file); close(file)
    return ok==1 ? s : ""
}
function parse(s){
    delete data; delete names; input=s; item(1)
    if(input !~ /^[[:space:]]*$/)fail("trailing data")
}
function load(path,    s,r,rc){
    while((rc=getline s <path)>0)r=r s "\n"
    close(path)
    if(rc<0||!length(r))return 0
    parse(r)
    raw=r
    return 1
}
function opt(k){return k in data ? data[k] : "-"}
function number(k,  v){
    v=opt(k)
    if(v!~/^(0|[1-9][0-9]*)$/||v+0>9007199254740991)fail("bad " k)
    return v+0
}
function flag(k,  v){
    v=opt(k)
    if(v!="true"&&v!="false")fail("bad " k)
    return v
}
function emit(stage,policy,save,restore,limit,low,win,p,v,elapsed,   gain,before,inc){
    before=previous
    gain=inc="-"
    if(low!="-"){
        if(previous!="-")gain=low-previous
        if(best!="-")inc=(low>best?low-best:0)
        if(best=="-"||low>best)best=low
        previous=low
    }
    if(p!="-"&&spent!="-")spent+=p
    if(v!="-"&&checks!="-")checks+=v
    print id,trial,status,stage,policy,save,restore,limit,low,before,gain,inc,win,p,v,spent,checks,elapsed,full,fullcheck,stages,pilot,pilot_limited,retained,final_lower,owner
}
END {
    FS=OFS="\t";OFMT=CONVFMT="%.17g"
    root=ENVIRON["ROOT"];sol=ENVIRON["SOL"]
    if(header)print "case","trial","status","stage","policy","saved","restored","limited","lower","previous_lower","gain","incumbent_gain","winner","work","verify_work","cumulative_work","cumulative_verify_work","stage_elapsed_ns","solve_work","solve_verify_work","proof_stages","pilot_lower","pilot_limited","retained_prior","final_lower","lower_owner"
    id=root;sub(/^.*\//,"",id)
    trial=owner=final_lower=pilot=previous=best=pilot_limited=retained=stages=full=fullcheck=spent=checks="-"
    status="PENDING"
    req=line(root "/request.tsv")
    if(req!=""){
        split(req,request);id=request[1];trial=request[2]
    }
    file=root "/run.tsv"
    if((getline h < file)>0 && (getline r < file)>0){
        if(split(r,row)!=split(h,titles))fail("incomplete trial")
        for(i in titles)run[titles[i]]=row[i]
        if(req!=""&&(id!=run["case"]||trial!=run["trial"]))fail("trial identity")
        id=run["case"];trial=run["trial"];status=run["status"]
        if(status=="bounded"||status=="optimal"){
            final_lower=run["lower"];owner=run["lower_owner"]
            if(final_lower!~/^[0-9]+$/||owner!~/^(evidence|certificate)$/)fail("invalid endpoint")
        }
    } else {
        split(line(root "/solve.time"),solve)
        split(line(root "/replay.time"),replay)
        if(solve[1]!=""&&solve[1]!=0&&solve[1]!=3)status="SOLVE_FAILED"
        else if(replay[1]!=""&&replay[1]!=0)status="REPLAY_FAILED"
    }
    close(file)
    if(!load(sol "/RUN.json")){
        if(final_lower!="-")fail("missing RUN.json for checked run")
        emit("-","no-run","-","-","-","-","-","-","-","-")
        exit
    }
    if(status=="PENDING")status="UNREPLAYED"
    full=number("work");fullcheck=number("verify_work")
    if(final_lower!="-"&&(full!=run["work"]||fullcheck!=run["verify_work"]))fail("trial cost mismatch")
    stages=("proof_stages" in data?number("proof_stages"):0)
    winner=(stages?number("winner"):-1)
    if(stages>1000||winner>=stages)fail("invalid stage count or winner")
    pilot_limited=opt("pilot_limited")
    retained=("retained_prior" in data?flag("retained_prior"):"false")
    if("campaign" in data){
        if(!match(raw,/"campaign"[[:space:]]*:[[:space:]]*\[([^][]*)\]/,found))fail("missing campaign array")
        entries=found[1]
        gsub(/^[[:space:]]+|[[:space:]]+$/,"",entries)
        if(length(entries)){
            if(entries!~/^\{.*\}$/)fail("invalid campaign")
            count=split(substr(entries,2,length(entries)-2),objects,/\}[[:space:]]*,[[:space:]]*\{/)
        }
    }
    if(stages!=count+0)fail("campaign size")
    for(i=0;i<stages;i++){
        parse("{" objects[i+1] "}")
        if(number("stage")!=i||opt("policy")!~/^[a-zA-Z0-9_-]+$/)fail("invalid stage or policy")
        policy[i]=data["policy"];save[i]=flag("saved");restore[i]=flag("restored");limit[i]=flag("limited")
        low[i]=number("lower");p[i]=number("work");v[i]=number("verify_work")
        producer+=p[i];verify+=v[i]
    }
    if(load(sol "/evidence/RESULT.json")&&opt("verified")=="true"&&opt("lower_available")=="true")pilot=number("lower_bound")
    if(owner=="evidence" && pilot!="-" && pilot!=final_lower)fail("evidence endpoint mismatch")
    previous=best=pilot
    # A missing transaction after a limited attempt has no lower endpoint.
    # Its reserved allowances still count. After an interrupted first
    # stage, certificate/ can belong to a separate terminal fallback.
    terminal=(!stages||retained=="true")
    terminal_low=terminal_p=terminal_v=terminal_ns="-"
    if(load(sol "/certificate/RESULT.json")){
        if(opt("verified")!="true")fail("unverified certificate metadata")
        terminal_low=number("lower_bound");terminal_p=number("work");terminal_v=number("verify_work")
        terminal_ns=opt("elapsed_ns")
        if(owner=="certificate" && terminal_low!=final_lower)fail("certificate endpoint mismatch")
        if(!terminal && stages==1 && limit[0]=="true" && low[0]==0 &&
           (terminal_low!=0||terminal_p!=p[0]||terminal_v!=v[0]))terminal=1
        if(!terminal&&(low[winner]!=terminal_low||p[winner]!=terminal_p||v[winner]!=terminal_v))fail("winner metadata mismatch")
    }
    # Include all charges before the campaign (probe, guidance, or prior
    # verification) in cumulative figures. Terminal work comes last.
    spent=full-producer;checks=fullcheck-verify
    if(terminal&&terminal_p!="-"&&retained!="true"){
        spent-=terminal_p;checks-=terminal_v
    }else if(terminal&&terminal_p=="-"&&stages&&retained!="true"){
        # Missing fallback counters preclude a chronological split.
        spent=checks="-"
    }
    if(spent!="-"&&(spent<0||checks<0))fail("stage charges exceed total")
    for(i=0;i<stages;i++){
        chosen=(i==winner&&!terminal)
        elapsed="-";lower=low[i]
        if(chosen)elapsed=terminal_ns
        else if(load(sol "/step-" i "/RESULT.json")){
            if(opt("verified")!="true"||number("lower_bound")!=low[i]||number("work")!=p[i]||number("verify_work")!=v[i])fail("step " i " metadata mismatch")
            elapsed=opt("elapsed_ns")
        }else if(limit[i]=="true"&&!low[i])lower="-"
        emit(i,policy[i],save[i],restore[i],limit[i],lower,(chosen?"true":"false"),p[i],v[i],elapsed)
    }
    if(terminal){
        name=(retained=="true"?"retained-prior":stages?"fallback":"terminal")
        if(retained=="true"){terminal_p=terminal_v=terminal_ns="-";if(owner=="certificate")terminal_low=final_lower}
        if(terminal_p=="-"){spent=full;checks=fullcheck}
        emit("-",name,"-","-","-",terminal_low,"-",terminal_p,terminal_v,terminal_ns)
    }
    if(spent!=full||checks!=fullcheck)fail("cumulative work mismatch")
}
AWK
    first=0
done
