#!/usr/bin/env python3
"""Source-blind App356 graph-owner/preparation/CLI integration originals.

Root alone executes. Expected topologies and all eight original-site scores
come from literal trees and four-state costs. The held protobuf field decoder
is transport only; no preparation/cache/report values supply the oracle.
"""
import argparse
import itertools
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MIB=1<<20
NAMES=tuple(f"family-complete-original-leaf-{chr(97+i)}" for i in range(8))
REFERENCE=b"AAAAAAAT"
IDENTITY=b"family-reference-v1"
COLUMNS=((2,2,1,2,2,1,1,1),(2,2,1,2,2,1,1,1),
         (2,1,2,2,1,2,1,1),(2,1,2,2,1,2,1,1),
         (1,2,2,1,2,2,1,1),(1,1,1,1,1,1,2,2),
         (2,2,2,2,2,2,2,2),(3,1,2,4,15,2,4,8))
MASKS={name:tuple(column[i] for column in COLUMNS) for i,name in enumerate(NAMES)}
LIMITS=("--memory-bytes",str(64*MIB),"--aggregate-bytes",str(512*MIB),
        "--controller-bytes",str(32*MIB),"--score-bytes",str(16*MIB),
        "--output-bytes",str(16*MIB),"--merge-bytes",str(32*MIB),
        "--seed-bytes",str(16*MIB),"--working-bytes",str(16*MIB),
        "--max-node-site-work","1000000000","--tile-sites","2")

def display(left,right,outside=False,rotation=False):
    a,b,c,d,e,f,g,h=NAMES
    x=(((a,b),c),((a,c),b),(a,(b,c)))[left]
    y=(((d,e),f),((d,f),e))[right]
    anchor=(y,x) if rotation else (x,y)
    return (anchor,(g,h)) if outside else ((anchor,g),h)

def costs(tree,site):
    if isinstance(tree,str):
        return tuple(0 if MASKS[tree][site]&(1<<state) else 10**8 for state in range(4))
    a,b=(costs(child,site) for child in tree)
    return tuple(min(a[x]+(x!=state) for x in range(4))+
                 min(b[x]+(x!=state) for x in range(4)) for state in range(4))

def objective(tree):
    total=ua=0
    for site,base in enumerate(REFERENCE):
        ref=b"ACGT".index(base)
        values=costs(tree,site)
        total+=min(value+(state!=ref) for state,value in enumerate(values))
        ua+=values[ref]!=min(values)
    return total,ua

def decode(data):
    names={};edges=[];reference=identity=None
    for field,payload in FIELDS(data):
        if field==4:
            assert reference is None;reference=payload
        elif field==3:
            assert identity is None;identity=payload
        elif field==2:
            entries=list(FIELDS(payload));assert len(entries)==len(dict(entries))
            row=dict(entries);assert row[1] not in names
            names[row[1]]=row.get(2,b"").decode()
        elif field==1:
            row={};changes=[]
            for key,value in FIELDS(payload):
                if key==5:
                    mutation=dict(FIELDS(value));alleles=mutation[3]
                    assert all(x<4 for x in alleles) and len(alleles)==len(set(alleles))
                    changes.append((mutation[1]-1,sum(1<<x for x in alleles)))
                else:row[key]=value
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference==REFERENCE and identity==IDENTITY
    children={};incoming=set()
    for parent,child,side,changes in edges:
        assert parent in names and child in names and child not in incoming and parent!=child
        assert len(changes)==len(dict(changes))
        assert all(0<=s<8 and 0<m<16 for s,m in changes)
        children.setdefault(parent,[]).append((side,child,changes));incoming.add(child)
    roots=set(names)-incoming;assert len(roots)==1
    root,=roots;visited=set();observed={}
    def walk(node,masks):
        assert node not in visited;visited.add(node)
        rows=sorted(children.get(node,()))
        if not rows:
            assert names[node] in NAMES and names[node] not in observed
            observed[names[node]]=tuple(masks);return names[node]
        assert not names[node]
        assert [side for side,_,_ in rows]==([0] if node==root else [0,1])
        parts=[]
        for _,child,changes in rows:
            current=list(masks)
            for site,mask in changes:current[site]=mask
            parts.append(walk(child,current))
        return parts[0] if node==root else tuple(parts)
    tree=walk(root,[1<<b"ACGT".index(base) for base in REFERENCE])
    assert visited==set(names) and observed==MASKS and len(edges)+1==len(names)==16
    return tree

def rows(output,tag):
    result=[]
    for line in output.splitlines():
        if line.startswith(tag+" "):
            entries=[word.split("=",1) for word in line.split() if "=" in word]
            assert len(entries)==len(dict(entries)),line
            result.append(dict(entries))
    return result

def one(output,tag):
    found=rows(output,tag);assert len(found)==1,(tag,found,output)
    return found[0]

def value(row,**expected):
    for key,wanted in expected.items():assert row[key]==str(wanted),(key,wanted,row)

def q(value):return json.dumps(str(value))
def load(path,name):return f"load(raw,{q(path)});rs_fold_input({name},raw);drop(raw);"
def begin(path):
    return load(path,"carrier")+f'rs_part_bank_begin(bank,carrier,clade({q(NAMES[0])},6),partitioned);'

class Runner:
    def __init__(self,options,artifacts):self.options=options;self.artifacts=artifacts;self.children=0
    def invoke(self,label,program,storage,workers,expected=0):
        self.children+=1
        prefix=self.artifacts/f"child-{self.children:02d}-{label}"
        prefix.with_suffix(".larch").write_text(program)
        try:
            result=subprocess.run([str(self.options.larch3),*LIMITS,"--storage",storage,"--workers",str(workers)],
                                  input=program,text=True,capture_output=True,timeout=120)
        except subprocess.TimeoutExpired as expired:
            for suffix,payload in ((".stdout",expired.stdout),(".stderr",expired.stderr)):
                prefix.with_suffix(suffix).write_text(payload.decode(errors="replace") if isinstance(payload,bytes) else payload or "")
            raise
        prefix.with_suffix(".stdout").write_text(result.stdout)
        prefix.with_suffix(".stderr").write_text(result.stderr)
        assert result.returncode==expected,(label,result.returncode,result.stdout,result.stderr)
        if not expected:assert not result.stderr,(label,result.stderr)
        print(f"preparation356_cli_child={self.children} label={label} exit={result.returncode}",flush=True)
        return result

def good(r,root,inputs,storage,workers):
    owned=root/"owned.pb";saved=root/"bank.snapshot";again=root/"restored.pb"
    script=begin(inputs[0])+load(inputs[1],"same")+"rs_part_bank_add(bank,same);"
    script+="rs_part_bank_add_chart(bank,same,6,6);rs_drop(same);"
    for name,path in zip(("left","right","other","rotation"),inputs[2:6]):
        script+=load(path,name)+f"rs_part_bank_add_chart(bank,{name},6,6);rs_drop({name});"
    script+=f'rs_part_bank_stats(bank);rs_part_bank_checkpoint(bank,{q(saved)});'
    script+='rs_chart_optimize(owned,bank,6,6,1000,8);rs_drop(carrier);rs_part_bank_retire(bank);'
    script+=f'rs_score(owned);rs_checkpoint(owned,{q(owned)});rs_drop(owned);objects;'
    result=r.invoke(f"produce-{storage}-{workers}",script,storage,workers)
    legacy=one(result.stdout,"rs_part_bank_add")
    value(legacy,changed=0,published=0,append_completed=1,family_reused=1,context_reused=1,seed_reused=1)
    additions=rows(result.stdout,"rs_part_bank_add_chart");assert len(additions)==5
    for i,row in enumerate(additions):
        value(row,append_attempted=1,append_completed=1,family_reused=int(i==0),context_reused=1,seed_reused=1,
              source_added=1,published=1,whole_duplicate=0,primary_changed=int(i!=0),
              before_version=i+1,after_version=i+2,append_new_options=(0 if i==0 else 2 if i==4 else 1),
              append_new_partitions=int(i==4))
        stage,append=int(row["stage_work"]),int(row["append_work"])
        assert append>0 and stage>=append,dict(stage_work=stage,append_work=append,row=row)
        print(f"preparation356_cli_stage stage_work={stage} append_work={append} other_stage_work={stage-append}",flush=True)
        assert int(row["work"])==sum(int(row[key]) for key in ("control_work","inspection_work","stage_work"))
        assert int(row["append_context_rows_reused"])==6
        assert int(row["preparation_origin_context_work"])>0 and int(row["preparation_origin_seed_work"])>0
        # Reused immutable preparation may still copy reports/strong handles.
        # The native parent checks unchanged owned bytes and full headroom.
        if i:assert int(row["append_metadata_copy_bytes"])>0
    tree=decode(owned.read_bytes())
    domain=[display(x,y) for x,y in itertools.product(range(3),range(2))]+[display(1,0,rotation=True)]
    expected=min(objective(item)[0] for item in domain)
    assert tree in domain and objective(tree)[0]==expected
    score=one(result.stdout,"rs_score");value(score,total=objective(tree)[0],ua=objective(tree)[1])
    empty=one(result.stdout,"objects")
    value(empty,graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    restored=f'rs_part_bank_restore(bank,{q(saved)});rs_chart_optimize(owned,bank,6,6,1000,8);rs_part_bank_retire(bank);'
    restored+=f'rs_score(owned);rs_checkpoint(owned,{q(again)});rs_drop(owned);objects;'
    result=r.invoke(f"restore-{storage}-{workers}",restored,storage,workers)
    assert decode(again.read_bytes())==tree
    value(one(result.stdout,"rs_score"),total=objective(tree)[0],ua=objective(tree)[1])
    value(one(result.stdout,"objects"),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)

def negative(r,root,inputs):
    forbidden=root/"forbidden.bank"
    prefix=begin(inputs[0])+load(inputs[6],"wrong")+"rs_part_bank_stats(bank);"
    script=prefix+f'rs_part_bank_add_chart(bank,wrong,6,6);rs_part_bank_checkpoint(bank,{q(forbidden)});'
    bad=r.invoke("wrong-nonprimary-observation",script,"chain",1,1)
    assert not forbidden.exists() and not rows(bad.stdout,"rs_part_bank_add_chart")
    assert one(bad.stdout,"rs_part_bank_stats")["bank_version"]=="1"
    script=begin(inputs[0])+load(inputs[1],"same")+f'rs_part_bank_add_chart(bank,same,6);rs_part_bank_checkpoint(bank,{q(forbidden)});'
    bad=r.invoke("malformed-command-no-publication",script,"chain",4,1)
    assert not forbidden.exists() and not rows(bad.stdout,"rs_part_bank_add_chart")

def main():
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True)
    parser.add_argument("--fixture",type=Path,required=True);parser.add_argument("--helpers",type=Path,required=True)
    options=parser.parse_args();sys.path.insert(0,str(options.helpers))
    global FIELDS
    from rs_scaffold_oracle import _fields as FIELDS
    root=Path(tempfile.mkdtemp(prefix="ogi-preparation356-cli-"))
    r=Runner(options,root)
    try:
        inputs=root/"inputs";inputs.mkdir()
        made=subprocess.run([str(options.fixture),"--emit",str(inputs)],capture_output=True,text=True,timeout=60)
        (root/"fixture.stdout").write_text(made.stdout)
        (root/"fixture.stderr").write_text(made.stderr)
        assert made.returncode==0,(made.stdout,made.stderr)
        paths=tuple(inputs/(name+".pb") for name in
                    ("carrier","same-primary","left","right","other-left","rotated","wrong-observation"))
        for storage,workers in itertools.product(("chain","cdra"),(1,4)):
            run=root/f"{storage}-{workers}";run.mkdir();good(r,run,paths,storage,workers)
        negative(r,root,paths)
        assert r.children==10
    except BaseException:
        print(f"preparation356_cli_failure_artifacts={root}",file=sys.stderr,flush=True)
        raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status="PASS",cli_children=r.children,fixture_children=1,
                          original_sites=8,weighted_patterns=6,backends=2,worker_modes=2,
                          current_domain_words=7,independent_whole_checks=8)))

if __name__=="__main__":main()
