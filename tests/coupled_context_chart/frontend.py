#!/usr/bin/env python3
"""Independent exact fixed-exterior chart, whole graft and adoption consumer."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types

_spec=importlib.util.spec_from_file_location("coupled_chart_machine",Path(__file__).parents[1]/"machine_session_original"/"machine_session.py")
machine=importlib.util.module_from_spec(_spec);_spec.loader.exec_module(machine)
require=machine.require

def row(body,prefix):
    lines=[line for line in body.splitlines() if line.startswith(prefix.encode())]
    require(len(lines)==1,"expected one public row: "+prefix)
    return {k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",lines[0])}

def n(values,key):
    require(key in values,"missing public field "+key)
    return int(values[key])

def graphs(body,count):require(n(row(body,"objects "),"graphs")==count,"unexpected graph count")

def invoke(context,label,args,ok=True):
    command=[str(a) for a in args]
    result=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=context.timeout)
    (context.directory/(label+".log")).write_bytes(result.stdout)
    (context.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":result.returncode},indent=2)+"\n")
    require((result.returncode==0)==ok,"unexpected owned child status: "+label)
    return result.stdout

def endpoint(body,name,total,enrich):
    r=row(body,"chart_context "+name+" ")
    require(r.get("objective")=="fixed_exterior_graft" and r.get("bound_scope")=="frozen_exterior_graft_family","wrong bound scope")
    for field in ("accepted","published","whole_total_available","whole_verified","witness_verified","observations_verified","clade_matched","boundary_ready","materialized","chart_initialized","chart_completed","chart_optimal","coupled_score_available","graft_family_optimum_available","completed"):
        require(n(r,field)==1,"missing checked exact whole endpoint: "+field)
    require(r.get("producer")=="charted_graft" and n(r,"total")==n(r,"coupled_score")==total and n(r,"baseline_total")==12,"wrong exact conditional objective")
    require(n(r,"source_root")==3 and n(r,"enrichment_enabled")==enrich and n(r,"max_source_variants")==2,"wrong authored controls")
    for field in ("source_bound_available","original_source_membership_available","unrestricted_optimum_claim"):
        require(n(r,field)==0,"conditional value transferred to original/global span")
    return r

def independently(context,label,path,total,receipt=None,at_most=False):
    body=invoke(context,label,[context.helper,"--verify-at-most" if at_most else "--verify",path,total])
    r=row(body,"independent_score ")
    if receipt is not None:require(n(r,"total")==n(receipt,"total") and n(r,"actual_ua")==n(receipt,"actual_ua"),"public TOTAL/actualUA differs from independent owned output")
    return r

def ordinary(context,source,witness):
    reference=context.directory/"script-coupled11.pb";enriched=context.directory/"script-enriched10.pb";adopted=context.directory/"script-adopted-best.pb";script=context.directory/"coupled.script"
    script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+");\n"
      "const source_root=3; const no_enrichment=0; const variant_cap=2;\n"
      "chart_context(R,S,W,source_root,no_enrichment,variant_cap); save(R,"+machine.quoted(reference)+");\n"
      "chart_context(E,S,W,source_root,1,variant_cap); save(E,"+machine.quoted(enriched)+");\n"
      "merger_begin(M,S); merger_add(M,E); merger_enrich(F,B,M,E,7,1,1,1); merger_retire(M);\n"
      "drop(S); drop(W); drop(R); drop(E); drop(F); validate(B); save(B,"+machine.quoted(adopted)+"); objects;\n")
    body=invoke(context,"ordinary",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra])
    r=endpoint(body,"R",11,0);e=endpoint(body,"E",10,1);graphs(body,1)
    a=row(body,"merger_enrich F ")
    for field in ("accepted","published","checkpoint_available","family_available","keeper_incumbent_verified","reference_identity_preserved"):
        require(n(a,field)==1,"normal adoption lost carried whole endpoint: "+field)
    require(n(a,"best_global_total")<=10 and n(a,"original_reference_id_bytes")==4,"ordinary producer lost incumbent/reference identity")
    independently(context,"script-coupled-score",reference,11,r);independently(context,"script-enriched-score",enriched,10,e);independently(context,"script-adopted-score",adopted,10,at_most=True)

def framed(context,source,witness,bad):
    first=context.directory/"session11.pb";best=context.directory/"session10.pb";after=context.directory/"session10-retired.pb"
    with machine.Session(context,"session",context.extra) as session:
        session.ready()
        body=machine.done(session.request(0,machine.native_load("S",source)+machine.native_load("W",witness)+machine.native_load("Bad",bad)+b"objects;\n",True),ok=True,committed=4);graphs(body,3)
        body=machine.done(session.request(1,b"chart_context(rejected,S,Bad,3,0,2);\n",True),ok=False,committed=0)
        rejected=row(body,"chart_context rejected ")
        require(n(rejected,"published")==n(rejected,"whole_total_available")==n(rejected,"clade_matched")==0,"nonclade witness published a graft")
        failures=[b"chart_context(S,S,W,3,0,2);\n",b"chart_context(invalid,S,W,3,2,2);\n",b"chart_context(invalid,S,W,3,0,0);\n",b"chart_context(invalid,S,W,3,0,17);\n",b"chart_context(invalid,S,W,0,0,2);\n"]
        identity=2
        for payload in failures:
            machine.done(session.request(identity,payload,True),ok=False,committed=0);identity+=1
            body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graphs(body,3)
            require(b"object invalid " not in body and b"object rejected " not in body,"refused context published an object")
        payload=b"const root=3; const enrich=0; const variants=2; chart_context(A,S,W,root,enrich,variants);\n"+machine.save("A",first)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=3);identity+=1;r=endpoint(body,"A",11,0);graphs(body,4)
        payload=b"const root=3; const enrich=1; const variants=2; chart_context(B,S,W,root,enrich,variants);\n"+machine.save("B",best)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=3);identity+=1;e=endpoint(body,"B",10,1);graphs(body,5)
        for key in ("source_slot","source_generation","witness_slot","witness_generation"):require(n(r,key)==n(e,key),"two calls lost immutable input generations")
        payload=b"drop(S); drop(W); drop(Bad);\n"+machine.save("B",after)+b"validate(A,B); objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=6);graphs(body,2);session.finish()
    require(best.read_bytes()==after.read_bytes(),"input retirement changed the owned whole graft")
    independently(context,"session-coupled-score",first,11,r);independently(context,"session-enriched-score",best,10,e);independently(context,"session-retired-score",after,10,e)

def limited(context,source,witness):
    cases=(("no-output",("--chart-outputs","0"),0,False),("early-preparation-cap",("--chart-work","1"),1,False),("bounded-chart-states",("--chart-states","1"),1,True))
    for label,flags,attempted,published in cases:
        never=context.directory/(label+"-never.pb");script=context.directory/(label+".script")
        script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+"); chart_context(O,S,W,3,0,2); drop(S); drop(W); validate(O); save(O,"+machine.quoted(never)+"); objects;\n")
        extra=list(context.extra)
        for flag in flags[::2]:
            if flag in extra:
                at=extra.index(flag);del extra[at:at+2]
        body=invoke(context,label,[context.executable,"--workers","1","--script",script,"--script-mode","submission",*extra,*flags],ok=published)
        r=row(body,"chart_context O ")
        require(n(r,"request_attempted")==attempted,"wrong bounded-request admission")
        require(n(r,"source_bound_available")==n(r,"original_source_membership_available")==n(r,"unrestricted_optimum_claim")==0,"bounded query invented Source/global authority")
        if published:
            require(n(r,"accepted")==n(r,"published")==n(r,"whole_total_available")==n(r,"whole_verified")==n(r,"chart_initialized")==1,"chart cap lost a real verified owned checkpoint")
            require(n(r,"chart_completed")==n(r,"chart_optimal")==n(r,"graft_family_optimum_available")==n(r,"completed")==0,"bounded checkpoint mistaken for an exact completion")
            total=n(r,"total");producer=r.get("producer")
            require(total in (11,12) and producer in ("charted_graft","witness_checkpoint"),"checkpoint outside the declared unenriched tiny family")
            if producer=="charted_graft":require(n(r,"coupled_score_available")==1 and n(r,"coupled_score")==total,"charted output does not attain its real bounded candidate")
            else:require(total==12,"witness checkpoint changed the original whole topology objective")
            independently(context,label+"-score",never,total,r);graphs(body,1)
        else:
            require(n(r,"accepted")==n(r,"published")==n(r,"whole_total_available")==0 and not never.exists(),"early refusal invented a checkpoint")
            if attempted:require(n(r,"chart_initialized")==n(r,"chart_completed")==n(r,"chart_optimal")==0,"preparation cap falsely reached chart enumeration")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable",required=True);parser.add_argument("--fixture-helper",required=True)
    parser.add_argument("--owned-directory",type=Path);parser.add_argument("--io-timeout",type=float,default=120)
    args=parser.parse_args();require(args.io_timeout>0,"positive host timeout required")
    directory=args.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="coupled-chart-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("coupled chart frontend evidence:",directory,flush=True)
    extra=("--memory-bytes",str(64<<20),"--aggregate-bytes",str(8<<30),"--controller-bytes",str(16<<20),"--working-bytes",str(16<<20),"--score-bytes",str(16<<20),"--output-bytes",str(32<<20),"--chart-work","200000000","--max-node-site-work","1000000")
    context=types.SimpleNamespace(executable=args.executable,helper=args.fixture_helper,directory=directory,timeout=args.io_timeout,extra=extra)
    source,witness,bad=(directory/name for name in ("source.pb","witness12.pb","nonclade-witness.pb"))
    invoke(context,"fixture-writer",[context.helper,"--write-fixtures",source,witness,bad])
    pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in (source,witness,bad)}
    ordinary(context,source,witness);framed(context,source,witness,bad);limited(context,source,witness)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest()==sha for path,sha in pins.items()),"input fixture changed")
    (directory/"PASS.json").write_text(json.dumps({"passed":True,"saved_whole_scores_and_actual_ua_independently_checked":True,"scope":"fixed exterior graft family; no originalSource/global authority","inputs":pins},indent=2)+"\n")

if __name__=="__main__":main()
