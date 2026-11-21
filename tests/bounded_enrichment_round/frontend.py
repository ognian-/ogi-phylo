#!/usr/bin/env python3
"""Independent bounded-round script/session consumer; Root executes Native."""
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
_spec=importlib.util.spec_from_file_location("bounded_round_machine_transport",_transport_path)
machine=importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(machine)
require=machine.require

def row(body,prefix):
    selected=[line for line in body.splitlines() if line.startswith(prefix.encode())]
    require(len(selected)==1,"expected one public response row for "+prefix)
    return {k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",selected[0])}

def n(values,key):
    require(key in values,"missing public field "+key)
    return int(values[key])

def graph_count(body,expected):
    require(n(row(body,"objects "),"graphs")==expected,"unexpected graph count")

def round_row(body,family,best,*,incumbent,seed_basis,total):
    values=row(body,"enrich_round "+family+" ")
    require(values.get("best")==best,"wrong paired best name")
    for field in ("accepted","published","checkpoint_available","family_available","round_complete","next_steering_ready","final_span_optimum_available","final_family_witness_verified","chart_gain_available","union_complete"):
        require(n(values,field)==1,"missing whole-round authority: "+field)
    require(n(values,"incumbent_supplied")==incumbent and n(values,"seed_basis")==seed_basis,"overload/basis mismatch")
    require(n(values,"best_global_total")==total and n(values,"best_global_actual_ua")==0,"wrong checked whole score")
    require(n(values,"final_family_witness_total")==total and n(values,"final_family_witness_actual_ua")==0,"wrong in-family witness")
    require(n(values,"deferred_code")==0 and n(values,"cancelled")==0 and n(values,"source_family_fallback")==0,"unexpected partial/refused round")
    return values

def invoke(context,label,args):
    command=[str(a) for a in args]
    result=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=context.timeout)
    (context.directory/(label+".log")).write_bytes(result.stdout)
    (context.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":result.returncode},indent=2)+"\n")
    require(result.returncode==0,"owned child failed: "+label)
    return result.stdout

def ordinary_script(context,source,prior):
    saved=context.directory/"script-best.pb";script=context.directory/"round.script"
    script.write_text("load(S,"+machine.quoted(source)+"); load(P,"+machine.quoted(prior)+");\n"
      "grammar_price(S);\n"
      "const seed_value=7; const target_cap=1; const outcome_cap=1; const basis_mode=1;\n"
      "enrich_round(F,B,S,P,seed_value,target_cap,outcome_cap,basis_mode);\n"
      "drop(S); drop(P); save(B,"+machine.quoted(saved)+"); validate(B); objects;\n")
    body=invoke(context,"script",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra])
    price=row(body,"grammar_price S ")
    require(n(price,"accepted")==n(price,"completed")==1 and n(price,"root_derivations")==3,"script structural derivations")
    round_row(body,"F","B",incumbent=1,seed_basis=0,total=5);graph_count(body,2)
    invoke(context,"script-score",[context.helper,"--verify-whole",saved,5])

def framed_session(context,source,prior):
    cheap=context.directory/"session-seed-best.pb";best=context.directory/"session-prior-best.pb";after=context.directory/"after-input-retirement.pb"
    with machine.Session(context,"session",context.extra) as session:
        session.ready()
        body=machine.done(session.request(0,machine.native_load("S",source)+machine.native_load("P",prior)+b"grammar_price(S); objects;\n",True),ok=True,committed=4)
        price=row(body,"grammar_price S ")
        require(n(price,"accepted")==n(price,"attempted")==n(price,"completed")==1 and n(price,"root_derivations")==3 and n(price,"root_derivations_capped")==0,"whole source formal derivations")
        require(n(price,"alternative_groups")==2 and n(price,"alternative_edges")==2 and n(price,"work")>0 and n(price,"query_current_bytes")==0,"structural price coverage/retirement")
        for field in ("frontier_width_prediction_available","whole_peak_prediction_available","score_bound_available"):require(n(price,field)==0,"invented structural authority")
        graph_count(body,2)
        # The identifier in the seven-argument seed position is an expression,
        # not an optional fourth graph name.
        payload=(b"const seed_value=7; const target_cap=1; const outcome_cap=1; const basis_mode=0;\n"
          b"enrich_round(CF,CB,S,seed_value,target_cap,outcome_cap,basis_mode);\n"+machine.save("CB",cheap))
        body=machine.done(session.request(1,payload,True),ok=True,committed=2)
        cheap_row=round_row(body,"CF","CB",incumbent=0,seed_basis=1,total=6)
        require(n(cheap_row,"source_slot")==n(price,"source_slot") and n(cheap_row,"source_generation")==n(price,"source_generation"),"price/round source generation mismatch")
        # The eight-argument prior is outside the old score-six span; its
        # independently checked whole score five must be union-added explicitly.
        payload=b"enrich_round(F,B,S,P,7,1,1,1);\n"+machine.save("B",best)+b"objects;\n"
        body=machine.done(session.request(2,payload,True),ok=True,committed=3)
        round_row(body,"F","B",incumbent=1,seed_basis=0,total=5);graph_count(body,6)
        failures=[b"enrich_round(same_pair,same_pair,S,7,1,1,1);\n",b"enrich_round(CF,unpublished_best,S,7,1,1,1);\n",b"enrich_round(zero_target,zero_best,S,7,0,1,1);\n",b"enrich_round(bad_outcome,bad_best,S,7,1,17,1);\n",b"enrich_round(bad_basis,bad_basis_best,S,7,1,1,2);\n"]
        identity=3
        for payload in failures:
            machine.done(session.request(identity,payload,True),ok=False,committed=0);identity+=1
            body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graph_count(body,6)
            for forbidden in (b"object same_pair ",b"object unpublished_best ",b"object zero_target ",b"object bad_outcome ",b"object bad_basis "):
                require(forbidden not in body,"rejected pair published an object")
        payload=b"".join(machine.native_load("hold%d"%k,source) for k in range(9))+b"objects;\n"
        body=machine.done(session.request(identity,payload),ok=True,committed=10);identity+=1;graph_count(body,15)
        machine.done(session.request(identity,b"enrich_round(last_family,last_best,S,P,7,1,1,1);\n"),ok=False,committed=0);identity+=1
        body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graph_count(body,15)
        require(b"object last_family " not in body and b"object last_best " not in body,"one-free-slot pair partially published")
        payload=b"".join(("drop(hold%d);\n"%k).encode() for k in range(9))+b"drop(S); drop(P);\n"+machine.save("B",after)+b"grammar_price(F); objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=14);graph_count(body,4)
        require(n(row(body,"grammar_price F "),"completed")==1,"owned family unavailable after input drops")
        session.finish()
    invoke(context,"session-seed-score",[context.helper,"--verify-whole",cheap,6])
    invoke(context,"session-prior-score",[context.helper,"--verify-whole",best,5])
    invoke(context,"session-retired-input-score",[context.helper,"--verify-whole",after,5])
    require(best.read_bytes()==after.read_bytes(),"retiring inputs changed the owned best output")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable",required=True)
    parser.add_argument("--fixture-helper",required=True)
    parser.add_argument("--owned-directory",type=Path)
    parser.add_argument("--io-timeout",type=float,default=60)
    args=parser.parse_args();require(args.io_timeout>0,"positive host timeout required")
    directory=args.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="bounded-round-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("bounded round frontend evidence:",directory,flush=True)
    extra=("--enrich-round-mode","eager","--memory-bytes",str(64<<20),"--aggregate-bytes",str(4<<30),"--controller-bytes",str(16<<20),"--working-bytes",str(16<<20),"--score-bytes",str(16<<20),"--output-bytes",str(32<<20),"--chart-work","200000000","--max-node-site-work","1000000")
    context=types.SimpleNamespace(executable=args.executable,helper=args.fixture_helper,directory=directory,timeout=args.io_timeout,extra=extra)
    source,prior=directory/"source.pb",directory/"prior.pb"
    invoke(context,"fixture-writer",[context.helper,"--write-fixtures",source,prior])
    pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in (source,prior)}
    ordinary_script(context,source,prior);framed_session(context,source,prior)
    require(all(hashlib.sha256(Path(p).read_bytes()).hexdigest()==sha for p,sha in pins.items()),"input fixture changed")
    (directory/"PASS.json").write_text(json.dumps({"passed":True,"whole_scores_independently_checked":True,"inputs":pins},indent=2)+"\n")

if __name__=="__main__":main()
