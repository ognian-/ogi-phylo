#!/usr/bin/env python3
"""Independent ordinary-producer and local-part public command consumers."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types

_transport_path=Path(__file__).parents[1]/"machine_session_original"/"machine_session.py"
_spec=importlib.util.spec_from_file_location("admitted_parts_machine_transport",_transport_path)
machine=importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(machine)
require=machine.require

def row(body,prefix):
    lines=[line for line in body.splitlines() if line.startswith(prefix.encode())]
    require(len(lines)==1,"expected one public row: "+prefix)
    return {k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",lines[0])}

def n(values,key):
    require(key in values,"missing public field "+key)
    return int(values[key])

def graphs(body,count):
    require(n(row(body,"objects "),"graphs")==count,"unexpected graph count")

def invoke(context,label,args):
    command=[str(a) for a in args]
    result=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=context.timeout)
    (context.directory/(label+".log")).write_bytes(result.stdout)
    (context.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":result.returncode},indent=2)+"\n")
    require(result.returncode==0,"owned child failed: "+label)
    return result.stdout

def admitted(body,family,best,prior):
    r=row(body,"merger_enrich "+family+" ")
    require(r.get("best")==best,"wrong paired best name")
    for key in ("accepted","published","producer_completed","producer_attempted","keeper_available","checkpoint_available","family_available","reference_identity_preserved"):
        require(n(r,key)==1,"missing valid owned handoff: "+key)
    require(n(r,"incumbent_supplied")==prior and n(r,"original_reference_id_bytes")==4,"lost original identity or optional prior")
    require(n(r,"keeper_total")<=5 and n(r,"best_global_total")<=5 and n(r,"keeper_actual_ua")==n(r,"best_global_actual_ua")==0,"lost checked whole incumbent")
    if prior:require(n(r,"keeper_incumbent_verified")==1,"supplied incumbent was not checked")
    require(n(r,"rounds_attempted")<=1 and n(r,"rounds_admitted")<=n(r,"rounds_attempted") and n(r,"neutral_admissions")<=1,"unbounded admission")
    # A valid checkpoint is useful even if a later bounded phase is incomplete.
    if n(r,"completed"):require(n(r,"admission_completed")==1,"completion without completed admission")
    return r

def local_summary(body,complete):
    r=row(body,"chart_part_summary P ")
    require(n(r,"accepted")==n(r,"summary_completed")==n(r,"chart_initialized")==1,"local summary unavailable")
    require(n(r,"nodes")==15 and n(r,"nonua_nodes")==14,"wrong closed local graph")
    for field in ("whole_context_gain_available","source_bound_available","future_frontier_prediction_available","whole_peak_prediction_available"):
        require(n(r,field)==0,"invented whole-tree or predicted authority")
    require(n(r,"chart_completed")==complete and n(r,"all_nonua_frontiers_complete")==complete,"summary completion confused with chart completion")
    if complete:
        require(n(r,"frontier_rows")==15 and n(r,"max_frontier_rows")==2 and n(r,"complete_nodes")==14,"wrong actual local frontier")
        require(n(r,"local_chart_optimum_available")==1 and n(r,"local_chart_lower_bound_available")==1 and n(r,"local_native_upper_bound_available")==1,"missing local exact optimum")
        require(n(r,"local_chart_lower_bound")==n(r,"local_native_upper_bound")==2 and n(r,"chart_work")>0,"wrong local reference-UA objective")
    else:
        require(n(r,"unstarted_nodes")==14 and n(r,"started_nodes")==n(r,"frontier_rows")==0,"unstarted frontier invented observations")
    return r

def ordinary(context,prior):
    saved=context.directory/"ordinary-best.pb";script=context.directory/"ordinary.script"
    script.write_text("load(I,"+machine.quoted(prior)+"); merger_begin(M,I); drop(I);\n"
      "const seed_value=7; const round_cap=1; const target_cap=1; const outcome_cap=1;\n"
      "merger_enrich(F,B,M,seed_value,round_cap,target_cap,outcome_cap);\n"
      "merger_retire(M); validate(B); save(B,"+machine.quoted(saved)+"); grammar_price(F); objects;\n")
    body=invoke(context,"ordinary",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra])
    admitted(body,"F","B",0);graphs(body,2)
    require(n(row(body,"grammar_price F "),"completed")==1,"handoff family not independently owned")
    invoke(context,"ordinary-score",[context.helper,"--verify-global",saved,5])

def producer_session(context,source,prior,wrong):
    before=context.directory/"builder-before-refusal.pb";after=context.directory/"builder-after-refusal.pb"
    best=context.directory/"session-best.pb";retired=context.directory/"session-best-retired.pb";next_best=context.directory/"session-next-best.pb"
    with machine.Session(context,"producer-session",context.extra) as session:
        session.ready()
        payload=machine.native_load("S",source)+machine.native_load("I",prior)+machine.native_load("J",wrong)+b"merger_begin(M,S); drop(S); objects;\n"
        body=machine.done(session.request(0,payload,True),ok=True,committed=6);graphs(body,2)
        payload=b"merger_publish_prepared(P0,M);\n"+machine.save("P0",before)+b"drop(P0);\n"
        machine.done(session.request(1,payload),ok=True,committed=3)
        body=machine.done(session.request(2,b"merger_enrich(rejected_family,rejected_best,M,J,7,1,1,1);\n",True),ok=False,committed=0)
        rejected=row(body,"merger_enrich rejected_family ")
        for key in ("accepted","published","producer_attempted","producer_public_add_attempts"):
            require(n(rejected,key)==0,"wrong-ID incumbent mutated producer/published outputs")
        payload=b"merger_publish_prepared(P1,M);\n"+machine.save("P1",after)+b"drop(P1); objects;\n"
        body=machine.done(session.request(3,payload),ok=True,committed=4);graphs(body,2)
        require(before.read_bytes()==after.read_bytes(),"preflight rejection changed the actual builder")
        failures=[b"merger_enrich(same,same,M,I,7,1,1,1);\n",b"merger_enrich(I,half,M,I,7,1,1,1);\n",b"merger_enrich(zero,zero_best,M,I,7,0,1,1);\n",b"merger_enrich(target,target_best,M,I,7,1,0,1);\n",b"merger_enrich(outcome,outcome_best,M,I,7,1,1,17);\n"]
        identity=4
        for payload in failures:
            machine.done(session.request(identity,payload,True),ok=False,committed=0);identity+=1
            body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graphs(body,2)
            for forbidden in (b"object same ",b"object half ",b"object zero ",b"object target ",b"object outcome "):
                require(forbidden not in body,"rejected pair was partly published")
        payload=b"const seed_value=7; const round_cap=1; const targets=1; const outcomes=1;\nmerger_enrich(F,B,M,I,seed_value,round_cap,targets,outcomes);\n"+machine.save("B",best)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=3);identity+=1
        admitted(body,"F","B",1);graphs(body,4)
        # Adopt the admitted family explicitly. A second ordinary handoff must
        # carry the independently checked global best, not resample it away.
        payload=b"merger_retire(M); merger_begin(N,F); merger_add(N,F); merger_enrich(F2,B2,N,B,11,1,1,1);\n"+machine.save("B2",next_best)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=6);identity+=1
        admitted(body,"F2","B2",1);graphs(body,6)
        payload=b"merger_retire(N); drop(I); drop(J);\n"+machine.save("B",retired)+b"validate(F,B,F2,B2); grammar_price(F2); objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=7);graphs(body,4)
        require(n(row(body,"grammar_price F2 "),"completed")==1,"adopted family depends on retired producer")
        session.finish()
    require(best.read_bytes()==retired.read_bytes(),"producer/input retirement altered owned best")
    for label,path in (("producer-best-score",best),("producer-retired-score",retired),("producer-repeat-score",next_best)):
        invoke(context,label,[context.helper,"--verify-global",path,5])

def part_session(context,part_source,other_source):
    saved=context.directory/"local-best.pb"
    with machine.Session(context,"part-session",context.extra) as session:
        session.ready()
        body=machine.done(session.request(0,machine.native_load("S",part_source)+machine.native_load("X",other_source)+b"chart_part_plan(S,4,5,2); chart_part_extract(P,S,2); objects;\n",True),ok=True,committed=5)
        graphs(body,3)
        # An existing destination cannot be overwritten or leave a partial pair.
        machine.done(session.request(1,b"chart_part_extract(P,S,2);\n"),ok=False,committed=0)
        body=machine.done(session.request(2,b"chart_begin(C,P); chart_part_summary(P,C);\n",True),ok=True,committed=2)
        initial=local_summary(body,0)
        # Foreign Source/part identities are rejected without replacing the
        # retained chart. The extracted graph holds no pin on its old Source.
        machine.done(session.request(3,b"chart_part_summary(S,C);\n"),ok=False,committed=0)
        body=machine.done(session.request(4,b"chart_part_summary(P,C); drop(S);\n"),ok=True,committed=2)
        repeated=local_summary(body,0)
        for field in ("chart_work","chart_events","chart_combinations","chart_states","chart_patterns"):
            require(n(initial,field)==n(repeated,field),"pure summary or rejected foreign inspection advanced chart")
        machine.done(session.request(5,b"drop(P);\n"),ok=False,committed=0)
        body=machine.done(session.request(6,b"chart_advance(C,1000000); chart_part_summary(P,C); chart_finish(W,C); chart_end(C); drop(P); drop(X);\n"+machine.save("W",saved)+b"validate(W); objects;\n",True),ok=True,committed=9)
        local_summary(body,1);graphs(body,1);session.finish()
    invoke(context,"local-reference-objective-score",[context.helper,"--verify-local",saved,2])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable",required=True);parser.add_argument("--fixture-helper",required=True)
    parser.add_argument("--owned-directory",type=Path);parser.add_argument("--io-timeout",type=float,default=90)
    args=parser.parse_args();require(args.io_timeout>0,"positive host timeout required")
    directory=args.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="admitted-parts-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("admitted enrichment/parts frontend evidence:",directory,flush=True)
    extra=("--enrich-round-mode","eager","--memory-bytes",str(64<<20),"--aggregate-bytes",str(8<<30),"--controller-bytes",str(16<<20),"--working-bytes",str(16<<20),"--score-bytes",str(16<<20),"--output-bytes",str(32<<20),"--chart-work","200000000","--max-node-site-work","1000000")
    context=types.SimpleNamespace(executable=args.executable,helper=args.fixture_helper,directory=directory,timeout=args.io_timeout,extra=extra)
    source,prior,part,wrong=(directory/name for name in ("source.pb","prior.pb","part-source.pb","wrong-id-prior.pb"))
    invoke(context,"fixture-writer",[context.helper,"--write-fixtures",source,prior,part,wrong])
    pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in (source,prior,part,wrong)}
    ordinary(context,prior);producer_session(context,source,prior,wrong);part_session(context,part,source)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest()==sha for path,sha in pins.items()),"input fixture changed")
    (directory/"PASS.json").write_text(json.dumps({"passed":True,"saved_scores_independently_checked":True,"local_and_whole_objectives_separate":True,"inputs":pins},indent=2)+"\n")

if __name__=="__main__":main()
