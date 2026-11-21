#!/usr/bin/env python3
"""Independent default retained ordinary rounds and post-producer handoff."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types
_spec=importlib.util.spec_from_file_location("ordinary_scaffold_machine",Path(__file__).parents[1]/"machine_session_original"/"machine_session.py")
machine=importlib.util.module_from_spec(_spec);_spec.loader.exec_module(machine)
require=machine.require
def rows(body,prefix):return [{k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",line)} for line in body.splitlines() if line.startswith(prefix.encode())]
def row(body,prefix):
    result=rows(body,prefix);require(len(result)==1,"expected one public row: "+prefix);return result[0]
def n(r,key):require(key in r,"missing public field "+key);return int(r[key])
def graphs(body,count):require(n(row(body,"objects "),"graphs")==count,"wrong owned graph count")
def invoke(c,label,args):
    command=[str(a) for a in args];r=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=c.timeout);(c.directory/(label+".log")).write_bytes(r.stdout);(c.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":r.returncode},indent=2)+"\n");require(r.returncode==0,"owned child failed: "+label);return r.stdout
def receipt(body,name,best,diversity):
    r=row(body,"enrich_round "+name+" ");require(r.get("best")==best,"paired output frame changed")
    for key in ("accepted","published","checkpoint_available","family_available","retained_path","round_complete","rf_value_available","rf_value_exact"):
        require(n(r,key)==1,"missing complete retained ordinary pair: "+key)
    require(n(r,"baseline_total")==12 and n(r,"best_global_total")==8 and n(r,"best_global_actual_ua")==0 and n(r,"rf_total")==8,"wrong exact fixed-port result")
    require(n(r,"eager_reference")==0 and n(r,"response_diversity")==diversity,"default mode/control mismatch")
    for key in ("initial_chart_attempted","initial_tension_attempted","final_chart_attempted","next_tension_attempted","published_family_optimum_available","final_span_optimum_available","chart_gain_available"):
        require(n(r,key)==0,"RF value transferred or obsolete Source prerequisite ran: "+key)
    if not n(r,"next_steering_ready"):require(n(r,"next_selected")==0 and not rows(body,"enrich_next_target "+best+" "),"stale target IDs escaped")
    regions=rows(body,"enrich_retained_region "+name+" ");require(len(regions)==2,"missing retained regional receipts")
    for region in regions:require(n(region,"whole_publications")==0,"local outcome eagerly published a whole tree")
    return r
def verify(c,label,path,score,receipt=None,at_most=False):
    actual=row(invoke(c,label,[c.helper,"--verify-at-most" if at_most else "--verify",path,score]),"independent_score ")
    if receipt:require(n(actual,"total")==n(receipt,"best_global_total") and n(actual,"actual_ua")==n(receipt,"best_global_actual_ua"),"saved TOTAL/actualUA differs from independent whole enumeration")
def ordinary(c,source,witness):
    for preference in ("on","off"):
        family=c.directory/(preference+"-family.pb");best=c.directory/(preference+"-best8.pb");script=c.directory/(preference+".script")
        script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+"); const seed=7; const targets=2; const outcomes=1; const basis=0; enrich_round(F,B,S,W,seed,targets,outcomes,basis); drop(S); drop(W); validate(F,B); save(F,"+machine.quoted(family)+"); save(B,"+machine.quoted(best)+"); objects;\n")
        body=invoke(c,"ordinary-"+preference,[c.executable,"--workers","1","--script",script,"--script-mode","submission",*c.extra,"--enrich-response-diversity",preference]);r=receipt(body,"F","B",int(preference=="on"));graphs(body,2);verify(c,preference+"-score",best,8,r);family_check=row(invoke(c,preference+"-source-span",[c.helper,"--verify-family",family]),"independent_family ");require(n(family_check,"source_span_preserved")==n(family_check,"observations_verified")==1,"ordinary family lost Source span")
def framed(c,source,witness):
    before=c.directory/"session-best8.pb";after=c.directory/"session-best8-retired.pb";family=c.directory/"session-family.pb"
    with machine.Session(c,"session",c.extra) as s:
        s.ready();body=machine.done(s.request(0,machine.native_load("S",source)+machine.native_load("W",witness)+b"objects;\n",True),ok=True,committed=3);graphs(body,2);identity=1
        for payload in (b'enrich_round(S,B,S,W,7,2,1,0);\n',b'enrich_round(F,F,S,W,7,2,1,0);\n',b'enrich_round(F,B,S,missing,7,2,1,0);\n',b'enrich_round(F,B,S,W,7,0,1,0);\n',b'enrich_round(F,B,S,W,7,2,1,2);\n'):
            machine.done(s.request(identity,payload,True),ok=False,committed=0);identity+=1;body=machine.done(s.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graphs(body,2)
        payload=b"const seed=7; const targets=2; const outcomes=1; const basis=0; enrich_round(F,B,S,W,seed,targets,outcomes,basis);\n"+machine.save("F",family)+machine.save("B",before)+b"objects;\n"
        body=machine.done(s.request(identity,payload,True),ok=True,committed=4);identity+=1;r=receipt(body,"F","B",1);graphs(body,4)
        body=machine.done(s.request(identity,b"drop(S); drop(W); validate(F,B);\n"+machine.save("B",after)+b"objects;\n",True),ok=True,committed=5);graphs(body,2);s.finish()
    require(before.read_bytes()==after.read_bytes(),"input retirement changed owned best");verify(c,"session-score",after,8,r);invoke(c,"session-source-span",[c.helper,"--verify-family",family])
def producer(c,source,witness):
    best=c.directory/"producer-best.pb";script=c.directory/"producer.script";script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+"); enrich_round(F,B,S,W,7,2,1,0); merger_begin(M,S); merger_add(M,B); merger_enrich(G,C,M,B,7,1,2,1); merger_retire(M); drop(S); drop(W); drop(F); drop(B); validate(G,C); drop(G); save(C,"+machine.quoted(best)+"); objects;\n")
    body=invoke(c,"producer",[c.executable,"--workers","1","--script",script,"--script-mode","submission",*c.extra]);r=row(body,"merger_enrich G ")
    for key in ("accepted","published","checkpoint_available","family_available","keeper_incumbent_verified","reference_identity_preserved"):require(n(r,key)==1,"normal producer handoff lost carried best/reference: "+key)
    require(n(r,"best_global_total")<=8 and n(r,"original_reference_id_bytes")==4,"normal producer erased incumbent/owned reference identity");graphs(body,1);verify(c,"producer-score",best,8,r,True)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--executable",required=True);p.add_argument("--fixture-helper",required=True);p.add_argument("--owned-directory",type=Path);p.add_argument("--io-timeout",type=float,default=120);a=p.parse_args();require(a.io_timeout>0,"positive timeout required");directory=a.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="ordinary-scaffold-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("ordinary scaffold frontend evidence:",directory,flush=True)
    extra=("--memory-bytes",str(128<<20),"--aggregate-bytes",str(16<<30),"--controller-bytes",str(32<<20),"--working-bytes",str(32<<20),"--score-bytes",str(32<<20),"--output-bytes",str(128<<20),"--chart-work","200000000","--max-node-site-work","1000000","--enrich-target-leaves","5:5")
    c=types.SimpleNamespace(executable=a.executable,helper=a.fixture_helper,directory=directory,timeout=a.io_timeout,extra=extra);source,witness=(directory/x for x in ("source.pb","raw-incumbent.pb"));invoke(c,"fixture-writer",[c.helper,"--write-fixtures",source,witness]);pins={str(x):hashlib.sha256(x.read_bytes()).hexdigest() for x in (source,witness)};ordinary(c,source,witness);framed(c,source,witness);producer(c,source,witness);require(all(hashlib.sha256(Path(x).read_bytes()).hexdigest()==sha for x,sha in pins.items()),"original fixtures changed");(directory/"PASS.json").write_text(json.dumps({"passed":True,"scope":"RF values separate from Source union; owned independently verified whole checkpoints","inputs":pins},indent=2)+"\n")
if __name__=="__main__":main()
