#!/usr/bin/env python3
"""Independent retained local-family script and framed-session consumer."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types

_spec=importlib.util.spec_from_file_location("local_family_machine",Path(__file__).parents[1]/"machine_session_original"/"machine_session.py")
machine=importlib.util.module_from_spec(_spec);_spec.loader.exec_module(machine)
require=machine.require

def rows(body,prefix):
    return [{k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",line)} for line in body.splitlines() if line.startswith(prefix.encode())]
def row(body,prefix):
    result=rows(body,prefix);require(len(result)==1,"expected one public row: "+prefix);return result[0]
def n(r,key):require(key in r,"missing public field "+key);return int(r[key])
def graphs(body,count):require(n(row(body,"objects "),"graphs")==count,"unexpected owned graph count")
def invoke(context,label,args,ok=True):
    command=[str(a) for a in args];result=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=context.timeout)
    (context.directory/(label+".log")).write_bytes(result.stdout);(context.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":result.returncode},indent=2)+"\n")
    require((result.returncode==0)==ok,"unexpected owned child status: "+label);return result.stdout
def family_receipt(body,name,baseline,mode,complete=True):
    r=row(body,"chart_enrich "+name+" ")
    require(r.get("output_kind")=="ordinary_fixed_scaffold_family","owned family has wrong object kind")
    for field in ("accepted","published","family_published","family_available","contains_checked_witness","witness_verified","observations_verified","baseline_total_available"):
        require(n(r,field)==1,"missing owned grammar or separate baseline receipt: "+field)
    require(n(r,"baseline_total")==baseline and n(r,"baseline_actual_ua")==0 and n(r,"completed")==int(complete),"baseline or completion changed")
    for field in ("whole_total_available","whole_verified","family_optimum_available","whole_publications","source_bound_available","original_source_membership_available"):
        require(n(r,field)==0,"ordinary family invented score/Source authority: "+field)
    require("total" not in r and "best_total" not in r,"family row exposed an ambiguous whole score")
    require(n(r,"output_nodes")>0 and n(r,"output_edges")>0,"empty family publication")
    return r
def independent(context,label,path,kind):
    body=invoke(context,label,[context.helper,"--verify-"+kind,path])
    if kind=="family":
        r=row(body,"independent_family ");require(n(r,"parses")==4 and n(r,"minimum")==11 and n(r,"relaxed")==10 and n(r,"stored_parse_cost")==18,"wrong exact joint family span")
    elif kind=="whole":
        r=row(body,"independent_score ");require(n(r,"total")==11 and n(r,"actual_ua")==3,"wrong fresh whole TOTAL/actualUA")
    else:
        r=row(body,"independent_neutral ");require(n(r,"parses")>=2 and n(r,"minimum")==3 and n(r,"identity")==1,"neutral family lacks useful identity-containing alternatives")
    return r

def ordinary(context,source,witness):
    family=context.directory/"script-owned-family.pb";best=context.directory/"script-joint-best11.pb";script=context.directory/"family.script"
    script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+");\n"
      "const seed=7; const mode=0; const starts=1; const variants=2; chart_enrich(F,S,W,\"2,15\",seed,mode,starts,variants);\n"
      "drop(S); drop(W); validate(F); save(F,"+machine.quoted(family)+"); chart_free(B,F); save(B,"+machine.quoted(best)+"); drop(F); validate(B); objects;\n")
    body=invoke(context,"ordinary",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra])
    family_receipt(body,"F",12,0);graphs(body,1)
    independent(context,"script-family-span",family,"family");independent(context,"script-whole-score",best,"whole")

def framed(context,source,witness):
    family=context.directory/"session-family.pb";after=context.directory/"session-family-after-retirement.pb";best=context.directory/"session-best11.pb"
    with machine.Session(context,"session",context.extra) as session:
        session.ready();body=machine.done(session.request(0,machine.native_load("S",source)+machine.native_load("W",witness)+b"objects;\n",True),ok=True,committed=3);graphs(body,2)
        identity=1
        for roots in ("2,2","2,6","2,4"):
            body=machine.done(session.request(identity,("chart_enrich(rejected,S,W,\""+roots+"\",7,0,1,2);\n").encode(),True),ok=False,committed=0);identity+=1
            r=row(body,"chart_enrich rejected ");require(n(r,"published")==n(r,"family_published")==0,"overlap published a subset")
            body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graphs(body,2);require(b"object rejected " not in body,"refused family escaped")
        for payload in (b'chart_enrich(invalid,S,W,"",7,0,1,2);\n',b'chart_enrich(invalid,S,W,"2",7,3,1,2);\n',b'chart_enrich(invalid,S,W,"2",7,0,9,2);\n',b'chart_enrich(invalid,S,W,"2",7,0,1,0);\n'):
            machine.done(session.request(identity,payload,True),ok=False,committed=0);identity+=1
        payload=b'const seed=7; const mode=0; const starts=1; const variants=2; chart_enrich(F,S,W,"2,15",seed,mode,starts,variants);\n'+machine.save("F",family)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=3);identity+=1;family_receipt(body,"F",12,0);graphs(body,3)
        payload=b"drop(S); drop(W); validate(F);\n"+machine.save("F",after)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=5);identity+=1;graphs(body,1)
        payload=b"chart_free(B,F);\n"+machine.save("B",best)+b"drop(F); validate(B); objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=5);graphs(body,1);session.finish()
    require(family.read_bytes()==after.read_bytes(),"Source/witness retirement altered owned family")
    independent(context,"session-family-span",after,"family");independent(context,"session-whole-score",best,"whole")

def neutral(context,source,witness):
    family=context.directory/"neutral-owned-family.pb";script=context.directory/"neutral.script"
    script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+"); chart_enrich(F,S,W,\"3\",7,1,1,2); drop(S); drop(W); validate(F); save(F,"+machine.quoted(family)+"); objects;\n")
    body=invoke(context,"neutral",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra]);r=family_receipt(body,"F",3,1);graphs(body,1)
    require(n(r,"local_families")==1 and n(r,"local_outcomes")>=2 and n(r,"neutral_outcomes")>0,"neutral proposals were discarded before owned family construction")
    independent(context,"neutral-owned-span",family,"neutral")

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("--executable",required=True);parser.add_argument("--fixture-helper",required=True);parser.add_argument("--owned-directory",type=Path);parser.add_argument("--io-timeout",type=float,default=120)
    args=parser.parse_args();require(args.io_timeout>0,"positive host timeout required");directory=args.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="local-families-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("local family frontend evidence:",directory,flush=True)
    extra=("--memory-bytes",str(128<<20),"--aggregate-bytes",str(16<<30),"--controller-bytes",str(32<<20),"--working-bytes",str(32<<20),"--score-bytes",str(32<<20),"--output-bytes",str(64<<20),"--chart-work","200000000","--max-node-site-work","1000000")
    context=types.SimpleNamespace(executable=args.executable,helper=args.fixture_helper,directory=directory,timeout=args.io_timeout,extra=extra)
    source,witness,ns,nw=(directory/name for name in ("joint-source.pb","joint-witness12.pb","neutral-source.pb","neutral-witness3.pb"));inputs=(source,witness,ns,nw)
    invoke(context,"fixture-writer",[context.helper,"--write-fixtures",*inputs]);pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
    ordinary(context,source,witness);framed(context,source,witness);neutral(context,ns,nw)
    require(all(hashlib.sha256(Path(p).read_bytes()).hexdigest()==sha for p,sha in pins.items()),"original synthetic inputs changed")
    (directory/"PASS.json").write_text(json.dumps({"passed":True,"scope":"explicit disjoint fixed-scaffold edited family; separate whole chart selection","native_author_tests_executed_by_root_only":True,"inputs":pins},indent=2)+"\n")
if __name__=="__main__":main()
