#!/usr/bin/env python3
"""Independent frozen-witness portfolio interpreter and framed consumer."""
import argparse
import hashlib
import importlib.util
import itertools
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types
_spec=importlib.util.spec_from_file_location("warm_portfolio_machine",Path(__file__).parents[1]/"machine_session_original"/"machine_session.py")
machine=importlib.util.module_from_spec(_spec);_spec.loader.exec_module(machine)
require=machine.require

def rows(body,prefix):
    return [{k.decode():v.decode() for k,v in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)",line)} for line in body.splitlines() if line.startswith(prefix.encode())]
def row(body,prefix):
    result=rows(body,prefix);require(len(result)==1,"expected one public row: "+prefix);return result[0]
def n(r,key):require(key in r,"missing public field "+key);return int(r[key])
def graphs(body,count):require(n(row(body,"objects "),"graphs")==count,"unexpected graph count")
def invoke(context,label,args):
    command=[str(a) for a in args];result=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=context.timeout)
    (context.directory/(label+".log")).write_bytes(result.stdout);(context.directory/(label+".json")).write_text(json.dumps({"argv":command,"exit_code":result.returncode},indent=2)+"\n")
    require(result.returncode==0,"owned child failed: "+label);return result.stdout
def verify(context,label,path,total,case,receipt=None,at_most=False):
    body=invoke(context,label,[context.helper,"--verify-at-most" if at_most else "--verify",path,total,case]);actual=row(body,"independent_score ")
    if receipt is not None:require(n(actual,"total")==n(receipt,"best_total") and n(actual,"actual_ua")==n(receipt,"best_actual_ua"),"owned score/actualUA differs from independent reload")

# Ordinary protobuf wire primitives, deliberately using the same small public
# field grammar as the older independent test_sampling_campaign.py helper.
def varint(data,position):
    value=shift=0
    while position<len(data) and shift<70:
        byte=data[position];position+=1;value|=(byte&127)<<shift
        if byte<128:return value,position
        shift+=7
    raise AssertionError("truncated/oversized protobuf varint")
def encoded_varint(value):
    result=bytearray()
    while value>=128:result.append((value&127)|128);value>>=7
    result.append(value);return bytes(result)
def wire_fields(data):
    position=0
    while position<len(data):
        first=position;key,position=varint(data,position);field,kind=key>>3,key&7;require(field>0,"zero protobuf field")
        if kind==0:value,position=varint(data,position)
        elif kind==2:
            size,position=varint(data,position);value=data[position:position+size];position+=size
        elif kind in (1,5):
            size=8 if kind==1 else 4;value=data[position:position+size];position+=size
        else:raise AssertionError("unsupported protobuf wire kind")
        require(position<=len(data),"truncated protobuf payload");yield field,kind,value,data[first:position]
def invariant_extension(source,destination,length):
    result=[];references=0
    for field,kind,value,raw in wire_fields(source.read_bytes()):
        if field==4:
            require(kind==2 and value==b"AAAA" and length>4,"unexpected original mixed reference")
            result.append(encoded_varint((4<<3)|2)+encoded_varint(length)+b"A"*length);references+=1
        else:result.append(raw)
    require(references==1,"missing/duplicate original reference");destination.write_bytes(b"".join(result))
def long_whole_oracle(path,length):
    nodes={};edges=[];reference=None;identity=None
    for field,kind,value,_ in wire_fields(path.read_bytes()):
        if field==3:identity=value
        elif field==4:reference=value
        elif field==2:
            cell=list(wire_fields(value));ids=[v for f,k,v,r in cell if f==1];names=[v for f,k,v,r in cell if f==2]
            require(len(ids)==1 and len(names)<=1 and ids[0] not in nodes,"invalid native node/sample record");nodes[ids[0]]=names[0] if names else None
        elif field==1:
            cell=list(wire_fields(value));plain={f:v for f,k,v,r in cell if f!=5};mutations=[]
            for f,k,payload,r in cell:
                if f!=5:continue
                m={mf:mv for mf,mk,mv,mr in wire_fields(payload)};packed=m.get(3,b"");alleles=[];at=0
                while at<len(packed):allele,at=varint(packed,at);alleles.append(allele)
                require(len(alleles)<=1,"nonconcrete native allele");mutations.append((m.get(1,0),m.get(2,0),alleles[0] if alleles else 0))
            edges.append((plain[2],plain[4],mutations))
    require(reference==b"A"*length and identity==b"anaa","long reference identity/coordinates changed")
    children={v:[] for v in nodes};parents={}
    for parent,child,_ in edges:
        require(parent in nodes and child in nodes and child not in parents,"whole endpoint is not an ordinary tree");parents[child]=parent;children[parent].append(child)
    roots=set(nodes)-set(parents);require(len(roots)==1 and len(edges)+1==len(nodes),"invalid ordinary whole extent");root=roots.pop();require(len(children[root])==1,"missing ordinary reference UA")
    states={root:{}};pending=list(edges);records=0
    while pending:
        ready=[edge for edge in pending if edge[0] in states];require(ready,"unreachable/cyclic whole endpoint")
        for edge in ready:
            parent,child,mutations=edge;state=dict(states[parent])
            for position,before,after in mutations:
                require(1<=position<=4 and before==state.get(position,0) and 0<=after<4 and before!=after,"invariant-tail mutation or inconsistent concrete transition")
                if after:state[position]=after
                else:state.pop(position,None)
                records+=1
            states[child]=state;pending.remove(edge)
    expected={b"y1":(0,0,0,0),b"y2":(0,1,1,1),b"y3":(1,0,0,0),b"y4":(1,1,1,1),b"e":(1,0,0,0),b"z":(0,0,0,0)}
    leaves={node for node in nodes if not children[node]};require({nodes[v] for v in leaves}==set(expected) and len(leaves)==6,"original leaf names/count changed")
    for leaf in leaves:require(tuple(states[leaf].get(s,0) for s in range(1,5))==expected[nodes[leaf]],"original leaf state changed")
    internal=[v for v in nodes if v!=root and children[v]];require(len(internal)<=9,"tiny exhaustive oracle domain exceeded")
    optimum=0;actual=0;actual_ua=0
    for site in range(1,5):
        fixed={root:0,**{v:expected[nodes[v]][site-1] for v in leaves}};best=None
        for assignment in itertools.product(range(4),repeat=len(internal)):
            labels={**fixed,**dict(zip(internal,assignment))};cost=sum(labels[p]!=labels[c] for p,c,_ in edges);best=cost if best is None else min(best,cost)
        literal=sum(states[p].get(site,0)!=states[c].get(site,0) for p,c,_ in edges);require(literal==best,"whole assignment is not independently optimal");optimum+=best;actual+=literal;actual_ua+=sum(states[c].get(site,0)!=0 for p,c,_ in edges if p==root)
    require(optimum==actual==records==6,"wrong exact full-reference whole TOTAL")
    def shape(node):return (0,nodes[node]) if node in leaves else (1,tuple(sorted(shape(child) for child in children[node])))
    return {"total":actual,"actual_ua":actual_ua,"nodes":len(nodes),"shape":shape(root)}
def summary(body,name,total,baseline,roots,mode,starts,complete=True):
    r=row(body,"chart_portfolio "+name+" ");require(r.get("scope")=="frozen_witness_portfolio" and r.get("preparation_scope")=="invocation","wrong portfolio scope")
    for key in ("accepted","published","whole_verified","whole_total_available","shared_witness_prepared"):require(n(r,key)==1,"missing checked owned best: "+key)
    require(n(r,"best_total")==total and n(r,"baseline_total")==baseline and n(r,"regions_requested")==len(roots) and n(r,"requested_roots")==len(roots),"wrong frozen baseline/minimum/root count")
    require(n(r,"mode")==mode and n(r,"starts")==starts and n(r,"max_source_variants")==2,"wrong authored controls")
    require(n(r,"completed")==int(complete) and n(r,"source_bound_available")==n(r,"portfolio_optimum_available")==n(r,"work_counter_saturated")==0,"wrong completion or Source/global authority")
    require(n(r,"shared_work")<=2*n(r,"shared_work_limit") and n(r,"metered_work")>=n(r,"shared_work"),"shared work mis-accounted")
    rr=rows(body,"chart_portfolio_region "+name+" ");require(len(rr)==len(roots),"missing explicit region rows")
    for i,item in enumerate(rr):
        require(n(item,"ordinal")==i and n(item,"source_root")==roots[i],"repeated roots reordered or hidden")
        if complete:
            require(n(item,"native_published")==n(item,"whole_score_available")==n(item,"witness_check_reused")==n(item,"boundary_preparation_reused")==1,"missing verified shared regional receipt")
            require(n(item,"witness_slot")==n(r,"witness_slot") and n(item,"witness_generation")==n(r,"witness_generation"),"region silently rebased witness")
            if mode:require(n(item,"reused_whole_observations")==n(item,"reused_outside")==1,"regional search did not reuse preparation")
    return r,rr
def warm_evidence(body,name):
    r=rows(body,"chart_portfolio_start "+name+" ");require(len(r)==3,"wrong declared total starts")
    require(r[0].get("kind")=="identity" and n(r[0],"initial_score")==12 and n(r[0],"final_score")==10,"identity restart replaced")
    require(r[1].get("kind")=="warm" and n(r[1],"started")==1 and n(r[1],"initial_score")==11 and n(r[1],"final_score")==10,"warm topology not used or path blocked")
    require(r[2].get("kind")=="random","random tail missing")
    admitted=[x for x in rows(body,"chart_portfolio_warm "+name+" ") if n(x,"admitted")]
    require(len(admitted)==1 and n(admitted[0],"score")==11 and n(admitted[0],"start")==1 and n(admitted[0],"candidate")==n(r[1],"input"),"warm rank/start provenance mismatch")
def ordinary(context,toy_source,toy_witness,mixed_source,mixed_witness):
    mixed=context.directory/"script-mixed5.pb";script=context.directory/"mixed.script"
    script.write_text("load(S,"+machine.quoted(mixed_source)+"); load(W,"+machine.quoted(mixed_witness)+"); const seed_value=7; const mode_value=1; const total_starts=1; const variants=2; chart_portfolio(B,S,W,\"5,2,2\",seed_value,mode_value,total_starts,variants); drop(S); drop(W); save(B,"+machine.quoted(mixed)+"); validate(B); objects;\n")
    body=invoke(context,"mixed-script",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra]);r,rr=summary(body,"B",5,6,[5,2,2],1,1);graphs(body,1);require(n(r,"best_region")==1 and [n(x,"total") for x in rr]==[6,5,5],"overlapping gains added or best tie changed");verify(context,"mixed-script-score",mixed,5,"mixed",r)
    cold=context.directory/"script-cold11.pb";warm=context.directory/"script-warm10.pb";adopted=context.directory/"script-adopted.pb";script=context.directory/"warm.script"
    script.write_text("load(S,"+machine.quoted(toy_source)+"); load(W,"+machine.quoted(toy_witness)+"); chart_portfolio(C,S,W,\"3\",7,0,3,2); save(C,"+machine.quoted(cold)+"); chart_portfolio(B,S,W,\"3\",7,2,3,2); save(B,"+machine.quoted(warm)+"); merger_begin(M,S); merger_add(M,B); merger_enrich(F,A,M,B,7,1,1,1); merger_retire(M); drop(S); drop(W); drop(C); drop(B); drop(F); save(A,"+machine.quoted(adopted)+"); validate(A); objects;\n")
    body=invoke(context,"warm-script",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra]);c,_=summary(body,"C",11,12,[3],0,3);w,_=summary(body,"B",10,12,[3],2,3);warm_evidence(body,"B");graphs(body,1)
    a=row(body,"merger_enrich F ");require(n(a,"published")==n(a,"reference_identity_preserved")==n(a,"keeper_incumbent_verified")==1 and n(a,"original_reference_id_bytes")==4 and n(a,"best_global_total")<=10,"explicit normal adoption lost best/reference")
    verify(context,"cold-script-score",cold,11,"toy",c);verify(context,"warm-script-score",warm,10,"toy",w);verify(context,"adopted-script-score",adopted,10,"toy",at_most=True)
def framed(context,toy_source,toy_witness,mixed_source,mixed_witness):
    mixed=context.directory/"session-mixed5.pb";toy=context.directory/"session-toy10.pb";mixed_after=context.directory/"session-mixed-retired.pb";toy_after=context.directory/"session-toy-retired.pb"
    with machine.Session(context,"session",context.extra) as session:
        session.ready()
        payload=machine.native_load("S",mixed_source)+machine.native_load("W",mixed_witness)+machine.native_load("TS",toy_source)+machine.native_load("TW",toy_witness)+b"objects;\n"
        body=machine.done(session.request(0,payload,True),ok=True,committed=5);graphs(body,4)
        failures=[b'chart_portfolio(invalid,S,W,"",7,1,1,2);\n',b'chart_portfolio(invalid,S,W,"2,,5",7,1,1,2);\n',b'chart_portfolio(invalid,S,W,"2,5,",7,1,1,2);\n',b'chart_portfolio(invalid,S,W,"2x",7,1,1,2);\n',b'chart_portfolio(invalid,S,W,"2,2,2,2,2,2,2,2,2",7,1,1,2);\n',b'chart_portfolio(invalid,S,W,"2",7,3,1,2);\n',b'chart_portfolio(invalid,S,W,"2",7,1,9,2);\n',b'chart_portfolio(invalid,S,W,"2",7,1,1,17);\n',b'chart_portfolio(S,S,W,"2",7,1,1,2);\n']
        identity=1
        for payload in failures:
            machine.done(session.request(identity,payload,True),ok=False,committed=0);identity+=1
            body=machine.done(session.request(identity,b"objects;\n"),ok=True,committed=1);identity+=1;graphs(body,4);require(b"object invalid " not in body,"invalid request published best")
        payload=b'const seed_value=7; const mode_value=1; const starts=1; const variants=2; chart_portfolio(B,S,W,"5,2,2",seed_value,mode_value,starts,variants);\n'+machine.save("B",mixed)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=3);identity+=1;m,rr=summary(body,"B",5,6,[5,2,2],1,1);graphs(body,5);require(n(m,"best_region")==1 and [n(x,"total") for x in rr]==[6,5,5],"frozen witness or earlier tie lost")
        payload=b'chart_portfolio(T,TS,TW,"3",7,2,3,2);\n'+machine.save("T",toy)+b"objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=3);identity+=1;t,_=summary(body,"T",10,12,[3],2,3);warm_evidence(body,"T");graphs(body,6);require(n(m,"source_slot")!=n(t,"source_slot") and n(m,"witness_slot")!=n(t,"witness_slot"),"invocation preparation reused across witnesses")
        payload=b"drop(S); drop(W); drop(TS); drop(TW);\n"+machine.save("B",mixed_after)+machine.save("T",toy_after)+b"validate(B,T); objects;\n"
        body=machine.done(session.request(identity,payload,True),ok=True,committed=8);graphs(body,2);session.finish()
    require(mixed.read_bytes()==mixed_after.read_bytes() and toy.read_bytes()==toy_after.read_bytes(),"input retirement changed owned best")
    verify(context,"session-mixed-score",mixed,5,"mixed",m);verify(context,"session-toy-score",toy,10,"toy",t);verify(context,"session-mixed-retired-score",mixed_after,5,"mixed",m);verify(context,"session-toy-retired-score",toy_after,10,"toy",t)
def bounded(context,source,witness):
    saved=context.directory/"bounded-baseline6.pb";script=context.directory/"bounded.script"
    script.write_text("load(S,"+machine.quoted(source)+"); load(W,"+machine.quoted(witness)+"); chart_portfolio(B,S,W,\"2,5,2\",7,0,1,2); drop(S); drop(W); save(B,"+machine.quoted(saved)+"); validate(B); objects;\n")
    body=invoke(context,"bounded-script",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*context.extra,"--chart-states","1"]);r,rr=summary(body,"B",6,6,[2,5,2],0,1,complete=False);graphs(body,1);require(n(r,"best_from_baseline")==1,"capped region replaced earlier equal baseline")
    for item in rr:require(n(item,"chart_completed")==n(item,"graft_family_optimum_available")==0,"capped region invented exact family value")
    verify(context,"bounded-baseline-score",saved,6,"mixed",r)
def publication_regression(context,source,witness):
    # Appended A columns contribute zero score but still require full-reference
    # whole assignment/publication. Every other protobuf field stays untouched.
    length=16384;local_work=9*length
    long_source=context.directory/"publication-long-source.pb";long_witness=context.directory/"publication-long-witness.pb";saved=context.directory/"publication-owned-fallback.pb"
    invariant_extension(source,long_source,length);invariant_extension(witness,long_witness,length)
    expected=long_whole_oracle(long_witness,length);two_pass_floor=2*(expected["nodes"]-1)*length
    require(local_work<(expected["nodes"]-1)*length and local_work<two_pass_floor,"fixture does not separate local and whole allowances")
    pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in (long_source,long_witness)}
    script=context.directory/"publication-budget.script"
    script.write_text("load(S,"+machine.quoted(long_source)+"); load(W,"+machine.quoted(long_witness)+"); chart_portfolio(B,S,W,\"2\",7,0,1,2); drop(S); drop(W); save(B,"+machine.quoted(saved)+"); validate(B); objects;\n")
    extra=list(context.extra);at=extra.index("--chart-work");extra[at+1]=str(local_work);whole_allowance=int(extra[extra.index("--max-node-site-work")+1]);require(whole_allowance>two_pass_floor,"whole allowance too small for independent two-pass bound")
    body=invoke(context,"publication-budget-regression",[context.executable,"--workers","1","--script",script,"--script-mode","submission",*extra,"--chart-states","1"])
    main,regions=summary(body,"B",6,6,[2],0,1,complete=False);graphs(body,1);region=regions[0]
    # An owned portfolio baseline alone cannot prove regional publication.
    require(n(region,"native_published")==n(region,"whole_score_available")==1 and n(region,"total")==6,"local cap prevented separately budgeted regional whole fallback")
    require(n(region,"completed")==n(region,"chart_completed")==n(region,"graft_family_optimum_available")==0,"regional fallback claimed exact completion")
    actual=long_whole_oracle(saved,length);require(actual["shape"]==expected["shape"],"fallback changed frozen whole topology")
    require(actual["total"]==n(main,"best_total")==n(region,"total") and actual["actual_ua"]==n(main,"best_actual_ua")==n(region,"actual_ua"),"regional/owned TOTAL or actualUA mismatch")
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest()==sha for path,sha in pins.items()),"long-reference input changed")
    proof={"reference_columns":length,"whole_nodes":expected["nodes"],"local_chart_work_limit":local_work,"whole_publication_allowance":whole_allowance,"full_reference_two_pass_lower_bound":two_pass_floor,"regional_whole_published":True,"incomplete":True,"exact_total":actual["total"],"actual_ua":actual["actual_ua"],"original_ref_and_leaf_observations_checked":True,"invariant_tail_cost":0,"owned_after_input_retirement":True,"inputs":pins}
    (context.directory/"publication-budget-proof.json").write_text(json.dumps(proof,indent=2)+"\n")
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("--executable",required=True);parser.add_argument("--fixture-helper",required=True);parser.add_argument("--owned-directory",type=Path);parser.add_argument("--io-timeout",type=float,default=150);parser.add_argument("--publication-regression-only",action="store_true");args=parser.parse_args();require(args.io_timeout>0,"positive host timeout required")
    directory=args.owned_directory
    if directory is None:directory=Path(tempfile.mkdtemp(prefix="warm-portfolio-original-"))
    else:directory.mkdir(parents=True,exist_ok=False)
    print("warm portfolio frontend evidence:",directory,flush=True)
    extra=("--memory-bytes",str(64<<20),"--aggregate-bytes",str(8<<30),"--controller-bytes",str(16<<20),"--working-bytes",str(16<<20),"--score-bytes",str(16<<20),"--output-bytes",str(32<<20),"--chart-work","200000000","--max-node-site-work","1000000")
    context=types.SimpleNamespace(executable=args.executable,helper=args.fixture_helper,directory=directory,timeout=args.io_timeout,extra=extra)
    toy_source,toy_witness,mixed_source,mixed_witness=(directory/name for name in ("toy-source.pb","toy-witness12.pb","mixed-source.pb","mixed-witness6.pb"));inputs=(toy_source,toy_witness,mixed_source,mixed_witness)
    invoke(context,"fixture-writer",[context.helper,"--write-fixtures",*inputs]);pins={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
    if not args.publication_regression_only:ordinary(context,*inputs);framed(context,*inputs);bounded(context,mixed_source,mixed_witness)
    publication_regression(context,mixed_source,mixed_witness)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest()==sha for path,sha in pins.items()),"input fixture changed")
    (directory/"PASS.json").write_text(json.dumps({"passed":True,"independent_whole_TOTAL_actualUA_reference_leaf_checks":True,"publication_budget_regression":True,"regression_only":args.publication_regression_only,"scope":"one frozen witness; independent regional candidates; no Source/global optimum","inputs":pins},indent=2)+"\n")
if __name__=="__main__":main()
