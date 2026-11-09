#!/usr/bin/env python3
"""Authored parent: runs only under Root; no author import/probe was performed.

Raw protobuf decoding, original observation equality and the complete four-state
DP below are independent. Ordered suppression/graft and SplitMix follow the
public CLOSED App358/App366 test contracts, without calling their test code.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile

MAX=(1<<64)-1
WEIGHTS=tuple(131 if p==0 else 1+(11*p)%17 for p in range(24))
REFERENCE=bytes(b'ACGT'[p%4] for p,w in enumerate(WEIGHTS) for _ in range(w))
IDENTITY=b'App367/raw-mask/all4refs/repeated-weight/v1'
NAMES=tuple(f'app367-leaf-{i:03d}' for i in range(10))
BASE=((((0,1),(2,3)),((4,5),(6,7))),(8,9))
PRIMARY=frozenset((4,5))
LIMITS=('--memory-bytes',str(128<<20),'--aggregate-bytes',str(512<<20),
 '--controller-bytes',str(16<<20),'--score-bytes',str(16<<20),'--output-bytes',str(16<<20),
 '--merge-bytes',str(16<<20),'--seed-bytes',str(16<<20),'--working-bytes',str(32<<20),
 '--max-node-site-work','1000000000','--tile-sites','3')

def fields(data,edge=False):
    at=0
    def integer():
        nonlocal at
        value=0
        for shift in range(0,70,7):
            assert at<len(data)
            b=data[at];at+=1
            assert shift<63 or (b&127)<=1
            value|=(b&127)<<shift
            if not b&128:return value
        raise AssertionError('overlong original protobuf varint')
    while at<len(data):
        tag=integer();kind=tag&7
        assert tag>>3
        if edge and tag>>3==6:assert kind==5
        if kind==0:yield tag>>3,integer()
        elif kind==5:
            # CLOSED native Edge.weight is field6 fixed32. It is transport
            # metadata, never an input to the raw unit-edge scientific score.
            assert edge and tag>>3==6 and len(data)-at>=4
            value=struct.unpack('<I',data[at:at+4])[0];at+=4
            yield tag>>3,value
        else:
            assert kind==2
            size=integer();assert size<=len(data)-at
            value=data[at:at+size];at+=size;yield tag>>3,value

def mask(leaf,p):
    x=1<<((p%4+1)%4);z=1<<((p%4+2)%4)
    return x|(z if leaf&1 else 0)

def nodes(tree,path=()):
    yield path,tree
    if not isinstance(tree,int):
        yield from nodes(tree[0],path+(0,));yield from nodes(tree[1],path+(1,))
def members(tree):return frozenset(n for _,n in nodes(tree) if isinstance(n,int))
def at(tree,path):
    for side in path:tree=tree[side]
    return tree
def replace(tree,path,value):
    if not path:return value
    out=list(tree);out[path[0]]=replace(out[path[0]],path[1:],value);return tuple(out)
def pairs(tree):
    leaves=sorted(members(tree));ids={};counter=len(leaves)
    for path,node in nodes(tree):
        if isinstance(node,int):ids[path]=leaves.index(node)
    def post(node,path=()):
        nonlocal counter
        if isinstance(node,int):return
        post(node[0],path+(0,));post(node[1],path+(1,));ids[path]=counter;counter+=1
    post(tree);out=[]
    for path,cut in nodes(tree):
        if not path:continue
        parent=path[:-1];sibling=parent+(1-path[-1],)
        residual=replace(tree,parent,at(tree,sibling));survivors={}
        for old,node in nodes(tree):
            if old[:len(path)]==path or old==parent:continue
            new=parent+old[len(sibling):] if old[:len(sibling)]==sibling else old
            survivors[old]=new
        assert set(survivors.values())=={p for p,_ in nodes(residual)}
        for target,new in survivors.items():
            if target==sibling:continue
            out.append((ids[path],ids[target],replace(residual,new,(at(residual,new),cut))))
    return sorted(out,key=lambda row:row[:2])
class Random:
    def __init__(self,state):self.state=state;self.draws=0
    def ordinal(self,bound):
        assert bound
        if bound==1:return 0
        threshold=(-bound&MAX)%bound
        while True:
            self.state=(self.state+0x9e3779b97f4a7c15)&MAX;x=self.state
            x=((x^(x>>30))*0xbf58476d1ce4e5b9)&MAX;x=((x^(x>>27))*0x94d049bb133111eb)&MAX;x^=x>>31;self.draws+=1
            if x>=threshold:return x%bound
def raw_costs(tree,p):
    if isinstance(tree,int):return tuple(0 if mask(tree,p)&(1<<s) else 10**9 for s in range(4))
    a,z=raw_costs(tree[0],p),raw_costs(tree[1],p)
    return tuple(min(a[s]+(s!=parent) for s in range(4))+min(z[s]+(s!=parent) for s in range(4)) for parent in range(4))
def score(tree):
    total=ua=0
    for p,w in enumerate(WEIGHTS):
        row=raw_costs(tree,p);free=min(row);u=int(row[p%4]!=free)
        closed=min(row[s]+(s!=p%4) for s in range(4));assert closed==free+u
        total+=w*closed;ua+=w*u
    return total,ua
def decode(data):
    names={};edges=[];reference=identity=None
    for field,payload in fields(data):
        if field==4:assert reference is None;reference=payload
        elif field==3:assert identity is None;identity=payload
        elif field==2:
            entries=list(fields(payload));assert len(entries)==len(dict(entries));row=dict(entries)
            assert row[1] not in names;names[row[1]]=row.get(2,b'').decode()
        elif field==1:
            row={};changes=[]
            for key,value in fields(payload,edge=True):
                if key==5:
                    mutation=dict(fields(value));alleles=mutation[3]
                    # Native writer uses repeated varints rather than packed
                    # bytes; accept both concrete protobuf representations.
                    if isinstance(alleles,int):alleles=[v for k,v in fields(value) if k==3]
                    else:
                        packed=alleles;alleles=[];index=0
                        while index<len(packed):
                            v=packed[index];index+=1;assert v<4;alleles.append(v)
                    assert alleles and len(alleles)==len(set(alleles)) and all(0<=x<4 for x in alleles)
                    changes.append((mutation[1]-1,sum(1<<s for s in alleles)))
                else:assert key not in row;row[key]=value
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference==REFERENCE and identity==IDENTITY
    incoming=set();children={}
    for parent,child,side,changes in edges:
        assert parent in names and child in names and parent!=child and child not in incoming
        assert len(changes)==len(dict(changes)) and all(0<=site<len(REFERENCE) and 0<m<16 for site,m in changes)
        incoming.add(child);children.setdefault(parent,[]).append((side,child,changes))
    root,=set(names)-incoming;seen=set();observed={}
    def visit(node,state):
        assert node not in seen;seen.add(node);rows=sorted(children.get(node,()))
        if not rows:
            assert names[node] in NAMES and names[node] not in observed
            observed[names[node]]=tuple(state);return NAMES.index(names[node])
        assert not names[node] and [r[0] for r in rows]==([0] if node==root else [0,1]);out=[]
        for _,child,changes in rows:
            current=list(state)
            for site,value in changes:current[site]=value
            out.append(visit(child,current))
        return out[0] if node==root else tuple(out)
    tree=visit(root,[1<<b'ACGT'.index(c) for c in REFERENCE])
    expected={name:tuple(mask(leaf,p) for p,w in enumerate(WEIGHTS) for _ in range(w)) for leaf,name in enumerate(NAMES)}
    assert seen==set(names) and observed==expected and len(names)==20 and len(edges)==19
    return tree
def bank_frames(data):
    at=0
    def raw(n):
        nonlocal at
        assert 0<=n<=len(data)-at
        out=data[at:at+n];at+=n;return out
    def word():return struct.unpack('<Q',raw(8))[0]
    assert raw(8)==b'L3PBANK\0';header=tuple(word() for _ in range(17))
    assert header[0:2]==(2,1) and header[3]<64 and word()==1
    partitions,derivations=word(),word();assert partitions and derivations
    for _ in range(partitions*6):word()
    for _ in range(3):
        for _ in range(word()):raw(word())
    out=[]
    for ordinal in range(header[3]+1):
        actual,normalization,objective=word(),word(),word()
        # CLOSED construction-provenance enum: lexical0/input-order1/explicit2.
        # Full BANK roundtrip provenance retention is also checked natively.
        assert actual==ordinal and normalization in (0,1,2) and objective==1
        out.append(raw(word()))
    assert raw(8)==b'L3PBEND\0' and at==len(data)
    return header,out
def trajectory(seed=19):
    tree=BASE;used=set();roster=[];records=[]
    for _ in range(2):
        rows=[]
        def visit(node,path=()):
            if isinstance(node,int):return 1
            a,z=visit(node[0],path+(0,)),visit(node[1],path+(1,))
            if path and a+z==4:rows.append((path,node))
            return a+z
        assert visit(tree)==10
        available=[i for i,(_,node) in enumerate(rows) if members(node) not in used]
        rng=Random(seed);ordinal=available[rng.ordinal(len(available))];path,original=rows[ordinal];seen={};donors=[];moves=duplicates=0
        for start in range(10):
            local=original
            if start:
                legal=[r for r in pairs(local) if PRIMARY in {members(n) for _,n in nodes(replace(tree,path,r[2]))}]
                if legal:local=legal[rng.ordinal(len(legal))][2]
            if local in seen:local=seen[local];duplicates+=1
            else:
                initial=local
                for _ in range(3):
                    legal=[r for r in pairs(local) if PRIMARY in {members(n) for _,n in nodes(replace(tree,path,r[2]))}]
                    moves+=len(legal);best=score(replace(tree,path,local));chosen=local
                    for _,_,candidate in legal:
                        value=score(replace(tree,path,candidate))
                        if value[0]<best[0]:best=value;chosen=candidate
                    if chosen==local:break
                    local=chosen
                else:raise AssertionError('authored bounded plateau not complete')
                seen[initial]=local
            whole=replace(tree,path,local)
            if whole!=tree and whole not in donors:donors.append(whole)
        selected=sorted(enumerate(donors),key=lambda r:(score(r[1])[0],r[0]))[:2]
        for _,donor in selected:
            if donor not in roster:roster.append(donor)
        records.append(dict(ordinal=ordinal,local=len(donors),retained=len(selected),discarded=len(donors)-len(selected),moves=moves,duplicates=duplicates,rng=rng.state))
        used.add(members(original));seed=rng.state
    assert any(r['discarded'] for r in records)
    return dict(best=tree,roster=roster,records=records,rng=seed,score=score(tree))
def rows(output,tag):
    out=[]
    for line in output.splitlines():
        if line.startswith(tag+' '):
            entries=[v.split('=',1) for v in line.split() if '=' in v];assert len(entries)==len(dict(entries));out.append(dict(entries))
    return out
def one(output,tag):
    out=rows(output,tag);assert len(out)==1,(tag,out,output);return out[0]
def values(row,**wanted):
    for key,value in wanted.items():assert row[key]==str(value),(key,value,row)
def quote(path):return json.dumps(str(path))
def load(path,label):return f'load(raw,{quote(path)});rs_fold_input({label},raw);drop(raw);'
class Runner:
    def __init__(self,args,root):self.args=args;self.root=root;self.children=0
    def run(self,label,text,expected=0,workers=1):
        self.children+=1;folder=self.root/f'{self.children:02d}-{label}';folder.mkdir();(folder/'input.larch').write_text(text)
        argv=[str(self.args.larch3),*LIMITS,'--storage','chain','--workers',str(workers)];(folder/'argv.json').write_text(json.dumps(argv)+'\n')
        with (folder/'stdout').open('w') as out,(folder/'stderr').open('w') as err:
            result=subprocess.run(argv,input=text,text=True,stdout=out,stderr=err,timeout=360)
        output=(folder/'stdout').read_text();error=(folder/'stderr').read_text()
        assert result.returncode==expected,(label,result.returncode,output,error)
        if not expected:assert not error,(label,error)
        return output,error
def setup(source):
    primary=next(i for i,(_,node) in enumerate(nodes(BASE)) if members(node)==PRIMARY)
    return load(source,'carrier')+'rs_part_bank_begin(bank,carrier,clade("app367-leaf-004",2),partitioned);'+f'rs_conditional_chart_builder_begin(builder,bank,2,6,"M:{primary}");'
def good(r,root,source):
    truth=trajectory();points=[]
    for workers in (1,4):
        point=root/f'workers-{workers}.pb';bank=root/f'workers-{workers}.bank';old=root/f'old-{workers}.pb';points.append(point)
        text=setup(source)+'rs_part_bank_carrier(held,bank);const seed=18+1;const low=2*2;const high=low;const loci=1+1;const starts=2*5;const work=1000000000;'
        text+='rs_locus_trajectory_whole(out,builder,seed,low,high,loci,starts,work);'
        text+=f'rs_part_bank_checkpoint(bank,{quote(bank)});rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);rs_score(out);rs_checkpoint(out,{quote(point)});rs_checkpoint(held,{quote(old)});rs_drop(out);rs_drop(held);objects;'
        output,_=r.run(f'owned-whole-workers-{workers}',text,workers=workers)
        aggregate=one('\n'.join(line for line in output.splitlines() if line.startswith('rs_locus_trajectory_whole out ')),'rs_locus_trajectory_whole')
        values(aggregate,published=1,domains_committed=1,loci_committed=2,loci_published=2,retain_per_locus=2,temporary_max_donors=16,owned_local_endpoints=1,total=truth['score'][0],ua=truth['score'][1],next_rng_state=truth['rng'])
        assert int(aggregate['work'])==sum(int(aggregate[k]) for k in ('seed_work','index_work','selector_work','locus_work','final_work','publication_work'))
        locus=rows(output,'rs_locus_trajectory_whole_locus');assert len(locus)==2
        for row,wanted in zip(locus,truth['records']):
            values(row,canonical_ordinal=wanted['ordinal'],local_endpoints=wanted['local'],retained_endpoints=wanted['retained'],discarded_endpoints=wanted['discarded'],moves_scored=wanted['moves'],start_duplicates=wanted['duplicates'],next_rng_state=wanted['rng'])
        assert decode(point.read_bytes())==truth['best'] and decode(old.read_bytes())==BASE
        header,payloads=bank_frames(bank.read_bytes());assert header[15:17]==truth['score']
        assert [decode(p) for p in payloads]==[truth['best'],*truth['roster']]
        for k,payload in enumerate(payloads):
            file=root/f'frame-{workers}-{k}.pb';file.write_bytes(payload)
            again,_=r.run(f'fresh-frame-{workers}-{k}',load(file,'fresh')+'rs_score(fresh);rs_drop(fresh);objects;')
            values(one(again,'rs_score'),total=score(decode(payload))[0],ua=score(decode(payload))[1]);values(one(again,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
        values(one(output,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    assert points[0].read_bytes()==points[1].read_bytes()
def negatives(r,source):
    for label,args,role in (('min','0,4,2,10,1000000000','MIN'),('max','4,3,2,10,1000000000','MAX'),('loci','4,4,17,10,1000000000','LOCI'),('starts','4,4,2,0,1000000000','STARTS'),('work','4,4,2,10,0','WORK')):
        output,error=r.run(label,'help;'+setup(source)+f'rs_locus_trajectory_whole(out,builder,19,{args});',1)
        assert not output and role in error and 'committed_commands=0;' in error
    for label,command in (('old-extra','rs_locus_trajectory(out,builder,19,4,4,2,10,1000000000);'),('new-short','rs_locus_trajectory_whole(out,builder,19,4,4,2,10);'),('new-extra','rs_locus_trajectory_whole(out,builder,19,4,4,2,10,1000000000,0);'),('overflow','rs_locus_trajectory_whole(out,builder,18446744073709551615+1,4,4,2,10,1000000000);')):
        output,error=r.run(label,'help;'+setup(source)+command,1);assert not output and 'committed_commands=0;' in error
def main():
    p=argparse.ArgumentParser();p.add_argument('--larch3',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True);args=p.parse_args();root=Path(tempfile.mkdtemp(prefix='ogi-app367-cli-'));r=Runner(args,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:done=subprocess.run([str(args.fixture),'--emit',str(inputs)],stdout=out,stderr=err,timeout=120)
        assert done.returncode==0;source=inputs/'source.pb';assert decode(source.read_bytes())==BASE
        good(r,root,source);negatives(r,source)
    except BaseException:print('app367_cli_failure_artifacts='+str(root),flush=True);raise
    print(json.dumps(dict(status='PASS',children=r.children,fixture_children=1,artifacts=str(root),oracle='raw-complete-original-mask-four-state',compact_observability='explicit-authored-policy-plus-native-status-and-materialization-authority')))
if __name__=='__main__':main()
