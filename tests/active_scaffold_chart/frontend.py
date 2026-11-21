#!/usr/bin/env python3
"""Independent owned fixed-scaffold joint-chart interpreter consumer."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types
_spec=importlib.util.spec_from_file_location("active_joint_machine",Path(__file__).parents[1]/"machine_session_original"/"machine_session.py")
machine=importlib.util.module_from_spec(_spec);_spec.loader.exec_module(machine)
require=machine.require
def row(body,prefix):
    lines=[line for line in body.splitlines() if line.startswith(prefix.encode())];require(len(lines)==1,"expected one public row: "+prefix)
    return {k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",lines[0])}
def n(r,key):require(key in r,"missing public field "+key);return int(r[key])
def graphs(body,count):require(n(row(body,"objects "),"graphs")==count,"wrong owned graph count")
def invoke(context,label,args,ok=True):
    command=[str(a) for a in args];r=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=context.timeout)
    (context.directory/(label+".log")).write_bytes(r.stdout);(context.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":r.returncode},indent=2)+"\n")
    require((r.returncode==0)==ok,"unexpected child status: "+label);return r.stdout
def receipt(body,name,exact=True):
    r=row(body,"chart_join "+name+" ");require(r.get("scope")=="fixed_scaffold_whole_family","wrong family scope")
    for key in ("accepted","published","baseline_total_available","whole_total_available","whole_verified"):
        require(n(r,key)==1,"missing separately checked owned whole output: "+key)
    require(n(r,"baseline_total")==22 and n(r,"baseline_actual_ua")==1 and n(r,"requested_carriers")==2,"wrong original-W baseline/carrier count")
    if exact:
        for key in ("completed","family_value_available","family_value_exact","strict_winner","output_family_member_verified","family_bound_available"):
            require(n(r,key)==1,"missing exact family winner receipt: "+key)
        require(n(r,"carriers_validated")==n(r,"requested_carriers")==2 and n(r,"scaffold_verified")==1,"carrier count or fixed scaffold validation changed")
        require(r.get("producer")=="chart" and n(r,"lifted_family_value")==n(r,"total")==19 and n(r,"fixed_offset")==3 and n(r,"active_columns")==4 and n(r,"active_classes")==3 and n(r,"inactive_cost")==3,"wrong exact original-column/offset value")
        require(n(r,"reduced_family_value_available")==1 and n(r,"reduced_family_value")==16,"fixed constant counted twice or lost")
        require(n(r,"baseline_kept")==n(r,"exact_nonwinner")==0,"winner confused with baseline")
    else:
        require(r.get("producer")=="baseline" and n(r,"baseline_kept")==1 and n(r,"total")==22,"bounded chart lost freshly assigned baseline")
        require(n(r,"completed")==n(r,"family_value_exact")==n(r,"exact_nonwinner")==n(r,"output_family_member_verified")==0,"bounded baseline invented exact/attainment authority")
    return r
def verify(context,label,path,total,expected):
    actual=row(invoke(context,label,[context.helper,"--verify",path,total]),"independent_score ")
    require(n(actual,"total")==n(expected,"total")==total and n(actual,"actual_ua")==n(expected,"actual_ua"),"saved original-coordinate TOTAL/actualUA differs from independent exhaustive check")
def ordinary(context,family,witness):
    for mode in ("active","full"):
        saved=context.directory/(mode+"-winner19.pb");owned=context.directory/(mode+"-family.pb");script=context.directory/(mode+".script")
        script.write_text("load(F,"+machine.quoted(family)+"); load(W,"+machine.quoted(witness)+"); chart_enrich(E,F,W,\"2,15\",7,0,1,2); drop(F); save(E,"+machine.quoted(owned)+"); chart_join(B,E,W,\"2,11\"); drop(E); drop(W); validate(B); save(B,"+machine.quoted(saved)+"); objects;\n")
        body=invoke(context,"ordinary-"+mode,[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra,"--enrich-outside-preparation",mode]);r=receipt(body,"B");graphs(body,1)
        e=row(body,"chart_enrich E ");require(n(e,"family_published")==n(e,"contains_checked_witness")==1 and n(e,"baseline_total")==22,"grammar handoff lost identity/baseline")
        for field in ("whole_total_available","whole_verified","whole_publications","family_optimum_available"):require(n(e,field)==0,"grammar handoff invented whole score authority")
        verify(context,mode+"-whole-score",saved,19,r)
def framed(context,family,witness):
    first=context.directory/"framed19.pb";retired=context.directory/"framed19-retired.pb"
    with machine.Session(context,"session",context.extra) as session:
        session.ready();body=machine.done(session.request(0,machine.native_load("F",family)+machine.native_load("W",witness)+b"objects;\n",True),ok=True,committed=3);graphs(body,2);identity=1
        for ports in ("2,2","2,4","2,15","0","1"):
            body=machine.done(session.request(identity,("chart_join(rejected,F,W,\""+ports+"\");\n").encode(),True),ok=False,committed=0);identity+=1
            r=row(body,"chart_join rejected ");require(n(r,"published")==n(r,"whole_total_available")==0,"invalid original-W ports published a subset")
            body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graphs(body,2)
        for payload in (b'chart_join(invalid,F,W,"");\n',b'chart_join(invalid,F,W,"2,11",7);\n',b'chart_join(invalid,F,W,"x");\n'):
            machine.done(session.request(identity,payload,True),ok=False,committed=0);identity+=1
        body=machine.done(session.request(identity,b'chart_join(B,F,W,"2,11");\n'+machine.save("B",first)+b"objects;\n",True),ok=True,committed=3);identity+=1;r=receipt(body,"B");graphs(body,3)
        body=machine.done(session.request(identity,b"drop(F); drop(W); validate(B);\n"+machine.save("B",retired)+b"objects;\n",True),ok=True,committed=5);graphs(body,1);session.finish()
    require(first.read_bytes()==retired.read_bytes(),"input retirement changed owned original whole winner")
    verify(context,"framed-whole-score",retired,19,r)
def bounded(context,family,witness):
    saved=context.directory/"bounded22.pb";script=context.directory/"bounded.script";script.write_text("load(F,"+machine.quoted(family)+"); load(W,"+machine.quoted(witness)+"); chart_join(B,F,W,\"2,11\"); drop(F); drop(W); validate(B); save(B,"+machine.quoted(saved)+"); objects;\n")
    extra=list(context.extra);at=extra.index("--chart-work");extra[at+1]="1"
    body=invoke(context,"bounded",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*extra]);r=receipt(body,"B",False);graphs(body,1);verify(context,"bounded-whole-score",saved,22,r)
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("--executable",required=True);parser.add_argument("--fixture-helper",required=True);parser.add_argument("--owned-directory",type=Path);parser.add_argument("--io-timeout",type=float,default=120);args=parser.parse_args();require(args.io_timeout>0,"positive timeout required")
    directory=args.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="active-scaffold-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("active scaffold frontend evidence:",directory,flush=True)
    extra=("--memory-bytes",str(128<<20),"--aggregate-bytes",str(16<<30),"--controller-bytes",str(32<<20),"--working-bytes",str(32<<20),"--score-bytes",str(32<<20),"--output-bytes",str(64<<20),"--chart-work","200000000","--max-node-site-work","1000000")
    context=types.SimpleNamespace(executable=args.executable,helper=args.fixture_helper,directory=directory,timeout=args.io_timeout,extra=extra);family,witness=(directory/p for p in ("family.pb","raw-witness.pb"));invoke(context,"fixture-writer",[context.helper,"--write-fixtures",family,witness]);pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in (family,witness)}
    ordinary(context,family,witness);framed(context,family,witness);bounded(context,family,witness)
    require(all(hashlib.sha256(Path(p).read_bytes()).hexdigest()==sha for p,sha in pins.items()),"input fixture changed")
    (directory/"PASS.json").write_text(json.dumps({"passed":True,"scope":"supplied fixed-scaffold FAMILY only; independent full original-column TOTAL-UA","inputs":pins},indent=2)+"\n")
if __name__=="__main__":main()
