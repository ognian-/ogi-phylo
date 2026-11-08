#!/usr/bin/env python3
"""SOURCE-blind C323 authored commands, exact sampled trees and paired archives.

Only Root executes this original. The two PB inputs carry complete literal
observations. A coordinate-only provider row translates independently checked
literal nodes to public source-form selection IDs; it supplies no RNG, score,
move, family, expected trajectory or winner. Every subprocess is owned/reaped.
"""
import argparse
import hashlib
import itertools
import json
import os
from pathlib import Path
import resource
import signal
import struct
import subprocess
import tempfile
import time

MIB=1<<20
MASK64=(1<<64)-1
WORK=1000000000
GAMMA=0x9e3779b97f4a7c15
IDENTITY=b'conditional355-sampled-eight-weighted-v1'
BASE=((((0,1),2),((3,4),5)),(6,7))
DONOR=((((0,2),1),((3,4),5)),(6,7))
PLAN='M:1,O:3,O:8,M:12'
SETS=((0,1,2,3,4,5),(0,1),(3,4),(6,7))
PRE=(1,3,8,12)
PARENTS=(MASK64,0,0,MASK64)
DEPTH=(1,2,2,1)
WEIGHTS=(3,2,2,1,1)
REP=(1,4,6,8,9)
SITE_CLASS=(0,0,0,1,1,2,2,3,4)
LIMITS=('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
        '--controller-bytes',str(32*MIB),'--score-bytes',str(16*MIB),
        '--output-bytes',str(16*MIB),'--merge-bytes',str(32*MIB),
        '--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
        '--max-node-site-work',str(WORK),'--tile-sites','2','--workers','4','--storage','chain')
FIELDS=tuple('configured current current_bank_version current_builder_version basis_bank_version basis_builder_version initial_rng_state next_rng_state draws_per_locus min_leaves max_leaves max_work cumulative_work max_classes tile_classes max_sources max_options max_derivations batches_committed loci_committed proposals_committed sources_committed requested_work effective_work requested_loci loci_attempted loci_completed proposals_attempted proposals_completed materialized whole_duplicates no_preserving_pairs sources_staged sources_published changed_ports rebuilt_ports compiled_nodes_new compiled_nodes_shared work_delta control_work plan_work selection_work protection_work proposal_work bank_work builder_work trace_work copied_bytes growth_copy_bytes trace_copy_bytes attempted_rng_state rng_draws attempted completed published stream_committed cancelled controller_current_bytes controller_peak_bytes domain_current_bytes domain_peak_bytes query_peak_bytes proposal_peak_bytes total_ns'.split())
PERSIST=tuple('configured current bank_version builder_version next_rng_state stream_work stream_max_work bytes work io_work identity_work structure_work rebuild_work verification_work published restored integrity_checked snapshot_matched temporary_created temporary_cleaned mapped_bytes copy_bytes io_peak_bytes domain_peak_bytes query_peak_bytes total_ns'.split())
PHASE=tuple('control_work plan_work selection_work protection_work proposal_work bank_work builder_work trace_work'.split())
CONFIG=tuple('logical_version initial_donors current_donors band_min_leaves band_max_leaves construction_max_work max_classes tile_classes max_sources max_options max_derivations domain_limit_bytes port_count mandatory_count optional_count'.split())
SCALAR=tuple('initial_rng_state next_rng_state draws_per_locus min_leaves max_leaves initial_bank_version initial_builder_version basis_bank_version basis_builder_version max_work work max_classes tile_classes max_sources max_options max_derivations bank_controller_limit_bytes domain_limit_bytes query_limit_bytes proposal_output_limit_bytes batches_committed loci_committed proposals_committed sources_committed control_work plan_work selection_work protection_work proposal_work bank_work builder_work trace_work'.split())
RUNTIME=tuple('workers_requested workers_used lanes_peak parallel_tiles serial_tiles serial_tail_tiles submitted succeeded failed peak_active_jobs planning_work kernel_work reduction_work scratch_peak_bytes runtime_control_bytes runtime_stack_bytes joins drains attempted prepared completed cancelled serial_fallback joined drained total_ns'.split())

def name(leaf):return f'scaffold-leaf-{leaf:03d}'
def quote(text):return json.dumps(str(text))
def masks(leaf):return tuple((2 if leaf<2 else 1) if s<3 else (2 if leaf in (0,2) else 1) if s<5 else 4 if s<7 else 8 if s==7 else 5 if leaf==0 else 1 for s in range(9))
def members(tree):return (tree,) if isinstance(tree,int) else tuple(sorted(members(tree[0])+members(tree[1])))
def nodes(tree,path=()):
    yield path,tree
    if not isinstance(tree,int):
        yield from nodes(tree[0],path+(0,));yield from nodes(tree[1],path+(1,))
def at(tree,path):
    for side in path:tree=tree[side]
    return tree
def replace(tree,path,value):
    if not path:return value
    rows=list(tree);rows[path[0]]=replace(rows[path[0]],path[1:],value);return tuple(rows)
def find(tree,desired):
    found=[(path,node) for path,node in nodes(tree) if members(node)==tuple(desired)]
    assert len(found)<=1
    return found[0] if found else None
def costs(tree,site):
    if isinstance(tree,int):return tuple(0 if masks(tree)[site]&(1<<state) else 10**6 for state in range(4))
    a,b=costs(tree[0],site),costs(tree[1],site)
    return tuple(min(a[x]+(x!=state) for x in range(4))+min(b[x]+(x!=state) for x in range(4)) for state in range(4))
def objective(tree):
    total=ua=0
    for site in range(9):
        row=costs(tree,site);total+=min(value+(state!=0) for state,value in enumerate(row));ua+=row[0]!=min(row)
    return total,ua

class Random:
    def __init__(self,seed):self.state=seed;self.draws=0
    def ordinal(self,bound):
        assert bound>0
        if bound==1:return 0
        threshold=(-bound&MASK64)%bound
        while True:
            self.state=(self.state+GAMMA)&MASK64;value=self.state
            value=((value^(value>>30))*0xbf58476d1ce4e5b9)&MASK64
            value=((value^(value>>27))*0x94d049bb133111eb)&MASK64
            value^=value>>31;self.draws+=1
            if value>=threshold:return value%bound

class Math:
    def __init__(self,coordinates,seed=0):
        assert objective(BASE)==(10,3) and objective(DONOR)==(11,3)
        # Creation IDs are fixture literals, independently related to paths.
        creation={};next_id=8
        def assign(tree,path=()):
            nonlocal next_id
            if isinstance(tree,int):creation[path]=tree;return
            assign(tree[0],path+(0,));assign(tree[1],path+(1,));creation[path]=next_id;next_id+=1
        assign(BASE);assert next_id==15
        assert sorted(coordinates)==list(range(15)) and len(set(coordinates.values()))==15
        self.ids={path:coordinates[index] for path,index in creation.items()}
        self.pairs=[]
        for side in range(2):
            child_path=(0,side);child=at(BASE,child_path);domain=[]
            for cut_path,cut in nodes(child):
                if not cut_path:continue
                parent=cut_path[:-1];sibling=at(child,parent+(1-cut_path[-1],))
                residual=replace(child,parent,sibling)
                # Keep every surviving source node ID when suppression changes
                # ancestor membership. Collapse only the sibling path step.
                sibling_path=parent+(1-cut_path[-1],);surviving={}
                for original_path,_ in nodes(child):
                    if original_path==parent or original_path[:len(cut_path)]==cut_path:continue
                    target_path=(parent+original_path[len(sibling_path):]
                                 if original_path[:len(sibling_path)]==sibling_path else original_path)
                    surviving[target_path]=self.ids[child_path+original_path]
                for target_path,target in nodes(residual):
                    if target==sibling:continue  # exact identity bridge
                    result=replace(residual,target_path,(target,cut))
                    whole=replace(BASE,child_path,result)
                    assert whole!=BASE and find(whole,SETS[0]) and find(whole,SETS[3])
                    domain.append((self.ids[child_path+cut_path],surviving[target_path],whole))
            domain.sort(key=lambda row:row[:2]);assert len(domain)==6 and len({row[2] for row in domain})==5
            assert all(find(row[2],SETS[1+side]) is None for row in domain)
            self.pairs.append(domain)
        self.random=Random(seed);self.seed=seed;self.roster=[BASE,DONOR];self.proposals=[];self.loci=0;self.batches=0
    def advance(self,loci):
        if not loci:return []
        rows=[]
        for locus in range(loci):
            for draw in range(8):
                before=self.random.state;raw=self.random.draws;ordinal=self.random.ordinal(6)
                cut,target,tree=self.pairs[draw%2][ordinal];duplicate=tree in self.roster
                if not duplicate:self.roster.append(tree)
                total,ua=objective(tree);assert ua==3 and (total==10 if draw%2 else total in (11,13))
                rows.append(dict(locus=self.loci+locus,draw=draw,ordinal=ordinal,cut=cut,target=target,
                                 initial=before,next=self.random.state,raw=self.random.draws-raw,duplicate=duplicate,total=total,ua=ua,tree=tree))
        self.loci+=loci;self.batches+=1;self.proposals+=rows;return rows
    def catalog(self):
        result=[]
        for port,required in enumerate(SETS):
            partitions=[]
            for source,tree in enumerate(self.roster):
                found=find(tree,required)
                if found is None:assert port in (1,2);continue
                path,node=found;key=tuple(members(child) for child in node)
                part=next((p for p in partitions if p['members']==key),None)
                if part is None:part=dict(members=key,sides=[[],[]]);partitions.append(part)
                def annotate(value):
                    for child in ((1,2) if port==0 else ()):
                        if members(value)==SETS[child]:return ('R',child)
                    return ('L',value) if isinstance(value,int) else ('B',annotate(value[0]),annotate(value[1]))
                for side in range(2):
                    annotation=annotate(node[side]);rows=part['sides'][side]
                    if any(old['tree']==annotation for old in rows):continue
                    preorder=next(i for i,(p,_) in enumerate(nodes(tree)) if p==path+(side,))
                    rows.append(dict(tree=annotation,source=source,preorder=preorder))
            result.append(partitions)
        return result
    def language(self):
        left=[];right=[]
        for tree in self.roster:
            for side,pool in enumerate((left,right)):
                value=at(tree,(0,side))
                if value not in pool:pool.append(value)
        words=[((a,b),(6,7)) for a,b in itertools.product(left,right)]
        assert len(words)<=36 and min(objective(tree)[0] for tree in words)==10
        return words

def fnv(data):
    value=14695981039346656037
    for byte in data:value=((value^byte)*1099511628211)&MASK64
    return value
def framed(raw,magic=b'L3CCAC1\0',count=5,tail=b'L3CCAE1\0',version=1):
    assert raw[:8]==magic and struct.unpack_from('<QQQ',raw,8)==(version,1,count)
    assert raw[-8:]==tail and struct.unpack_from('<QQ',raw,len(raw)-24)==(len(raw)-24,fnv(raw[:-24]))
    sections={};offsets={};tags={};at0=32
    for tag in range(1,count+1):
        actual,size=struct.unpack_from('<QQ',raw,at0);assert actual==tag and size<=len(raw)-at0-16
        tags[tag]=at0;at0+=16;offsets[tag]=at0;sections[tag]=raw[at0:at0+size];at0+=size
    assert at0==len(raw)-24
    return sections,offsets,tags
class Reader:
    def __init__(self,data):self.data=data;self.at=0
    def word(self):
        assert self.at+8<=len(self.data);value,=struct.unpack_from('<Q',self.data,self.at);self.at+=8;return value
    def words(self,n):return tuple(self.word() for _ in range(n))
    def raw(self,n):
        assert self.at+n<=len(self.data);value=self.data[self.at:self.at+n];self.at+=n;return value
    def blob(self):return self.raw(self.word())
    def done(self):assert self.at==len(self.data)
def compact_masks(masks,reference):
    # Canonical expected stream comes from every complete literal mask.
    masks=bytes(masks);assert 0<=reference<4 and all(1<=m<=15 for m in masks)
    result=bytearray();ref=1<<reference
    for first in range(0,len(masks),64):
        block=masks[first:first+64];changed=[(i,m) for i,m in enumerate(block) if m!=ref]
        if not changed:result.append(0)
        elif 2+2*len(changed)<1+len(block):
            result.extend((1,len(changed)))
            for i,m in changed:result.extend((i,m))
        else:result.append(2);result.extend(block)
    return bytes(result)


def snapshot(data,math,compact=False):
    c=Reader(data);count=c.word();assert count==len(math.roster) and c.words(count)==tuple(range(count))
    assert c.words(3)==(8,9,5) and c.blob()==IDENTITY
    assert tuple(c.blob().decode() for _ in range(8))==tuple(name(leaf) for leaf in range(8))
    assert c.raw(9)==bytes(9) and c.words(9)==SITE_CLASS
    for k in range(5):
        assert c.words(3)==(REP[k],WEIGHTS[k],0)
        values=bytes(masks(leaf)[REP[k]-1] for leaf in range(8))
        expected=compact_masks(values,0) if compact else values
        assert c.raw(len(expected))==expected
    tree_spans=[]
    for expected in math.roster:
        start=c.at;n,root=c.words(2);assert n==15 and root<n
        built=[];used=[]
        for i in range(n):
            leaf,children=c.words(2);assert children in (0,2)
            if children:
                assert leaf==MASK64;a,b=c.words(2);assert a<i and b<i and a!=b;built.append((built[a],built[b]))
            else:assert leaf<8;used.append(leaf);built.append(leaf)
        assert sorted(used)==list(range(8)) and built[root]==expected
        tree_spans.append((start,c.at))
    c.done();return tree_spans
def annotation(c,marks=None):
    count=c.word();assert 0<count<64;built=[];children=[];leaf_positions=[]
    for i in range(count):
        kind=c.word();assert kind in (0,1,2)
        if kind==0:
            leaf_positions.append(c.at);leaf=c.word();assert leaf<8;built.append(('L',leaf));children.append(())
        elif kind==2:
            port=c.word();assert port<4;built.append(('R',port));children.append(())
        else:
            a,b=c.words(2);assert a<i and b<i and a!=b;built.append(('B',built[a],built[b]));children.append((a,b))
    seen=set()
    def visit(i):
        assert i not in seen;seen.add(i)
        for child in children[i]:visit(child)
    visit(count-1);assert len(seen)==count
    if marks is not None and 'leaves' not in marks and len(leaf_positions)>=2:marks['leaves']=leaf_positions[:2]
    return built[-1]
def archive(path,math):
    raw=Path(path).read_bytes();sections,offsets,tags=framed(raw)
    c=Reader(sections[1]);config=dict(zip(CONFIG,c.words(15)));c.done()
    assert (config['logical_version'],config['initial_donors'],config['current_donors'])==(len(math.roster)-1,1,len(math.roster)-1)
    assert (config['band_min_leaves'],config['band_max_leaves'],config['construction_max_work'],config['tile_classes'])==(2,6,WORK,2)
    assert (config['domain_limit_bytes'],config['port_count'],config['mandatory_count'],config['optional_count'])==(32*MIB,4,2,2)
    spans=snapshot(sections[2],math)
    c=Reader(sections[3]);assert c.word()==4;plan_offsets=[];lineage=[]
    for port in range(4):
        plan_offsets.append(c.at);ordinal,pre,role,parent,depth,leaves,fr,cr,n=c.words(9)
        assert (ordinal,pre,role,parent,depth,leaves,n)==(port,PRE[port],int(port in (1,2)),PARENTS[port],DEPTH[port],len(SETS[port]),len(SETS[port]))
        assert c.words(n)==SETS[port] and 1<=fr<=config['logical_version'] and 1<=cr<=config['logical_version'];lineage.append((fr,cr))
    c.done();c=Reader(sections[4]);assert c.words(3)==(4,1,len(math.language()));compiled=c.words(4);assert all(compiled);marks={}
    for port,parts in enumerate(math.catalog()):
        selectors=sum(len(p['sides'][0])*len(p['sides'][1]) for p in parts)
        assert c.words(5)==(port,selectors,1,selectors,len(parts))
        for pi,part in enumerate(parts):
            assert c.word()==pi
            for side in range(2):assert c.words(c.word())==part['members'][side]
            for side in range(2):
                assert c.word()==len(part['sides'][side])
                for ordinal,row in enumerate(part['sides'][side]):
                    assert c.words(3)==(ordinal,row['source'],row['preorder']) and annotation(c,marks)==row['tree']
    assert annotation(c,marks)==('B',('R',0),('R',3)) and c.word()==5
    shapes=[];fragment_offsets=[]
    for p in range(5):
        fragment_offsets.append(offsets[4]+c.at)
        ordinal,revision,*shape=c.words(6);assert ordinal==(p if p<4 else MASK64) and 1<=revision<=config['logical_version']
        if p<4:assert revision==lineage[p][1]
        shapes.append(shape)
    assert tuple(sum(row[k] for row in shapes) for k in range(4))==compiled;c.done()
    c=Reader(sections[5]);assert c.words(4)==(1,1,1,1)
    policy=c.words(6);assert policy[0]==WORK and policy[2]==2 and policy[1]>=5 and 1<=policy[3]<=64 and 1<=policy[4]<=64 and 1<=policy[5]<=100000
    for expected in (SETS[0],(0,1,2),(3,4,5)):assert c.words(c.word())==expected
    scalar_offset=c.at;boundary=dict(zip(SCALAR,c.words(32)));c.done()
    added=len(math.roster)-2
    for key,value in dict(initial_rng_state=math.seed,next_rng_state=math.random.state,draws_per_locus=8,min_leaves=6,max_leaves=6,initial_bank_version=2,initial_builder_version=1,basis_bank_version=2+added,basis_builder_version=1+added,max_work=WORK,tile_classes=2,bank_controller_limit_bytes=32*MIB,domain_limit_bytes=32*MIB,query_limit_bytes=16*MIB,proposal_output_limit_bytes=16*MIB,batches_committed=math.batches,loci_committed=math.loci,proposals_committed=len(math.proposals),sources_committed=added).items():assert boundary[key]==value,(key,boundary,value)
    assert boundary['work']==sum(boundary[key] for key in PHASE) and 0<boundary['work']<=boundary['max_work']
    for key,cap0 in zip(('max_classes','tile_classes','max_sources','max_options','max_derivations'),policy[1:]):assert 0<boundary[key]<=cap0
    assert 'leaves' in marks
    return dict(raw=raw,sections=sections,offsets=offsets,tags=tags,config=config,boundary=boundary,scalar=offsets[5]+scalar_offset,plans=[offsets[3]+p for p in plan_offsets],tree_spans=[(offsets[2]+a,offsets[2]+b) for a,b in spans],annotation_leaves=[offsets[4]+p for p in marks['leaves']],fragments=fragment_offsets)

def pb_fields(data):
    at0=0
    def integer():
        nonlocal at0
        value=shift=0
        while True:
            assert at0<len(data);byte=data[at0];at0+=1;value|=(byte&127)<<shift
            if byte<128:return value
            shift+=7;assert shift<70
    while at0<len(data):
        key=integer();field,kind=key>>3,key&7
        if kind==0:value=integer()
        elif kind==2:size=integer();assert size<=len(data)-at0;value=data[at0:at0+size];at0+=size
        elif kind in (1,5):size=8 if kind==1 else 4;value=data[at0:at0+size];at0+=size
        else:raise AssertionError(kind)
        yield field,value
def owned(path,allowed):
    names={};edges=[];reference=identity=None
    for field,value in pb_fields(Path(path).read_bytes()):
        if field==3:assert identity is None;identity=value
        elif field==4:assert reference is None;reference=value
        elif field==2:
            row=dict(pb_fields(value));assert row[1] not in names;names[row[1]]=row.get(2,b'').decode()
        elif field==1:
            row={};changes=[]
            for k,v in pb_fields(value):
                if k==5:
                    mutation=dict(pb_fields(v));alleles=mutation[3]
                    if isinstance(alleles,int):alleles=[alleles]
                    else:alleles=list(alleles)
                    assert all(a<4 for a in alleles);changes.append((mutation[1]-1,sum(1<<a for a in alleles)))
                else:row[k]=v
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference==b'A'*9 and identity==IDENTITY
    children={};incoming=set()
    for parent,child,side,changes in edges:
        assert child not in incoming and parent in names and child in names;incoming.add(child);children.setdefault(parent,[]).append((side,child,changes))
    roots=set(names)-incoming;assert len(roots)==1;root,=roots;seen=set();observed={}
    def visit(node,state):
        assert node not in seen;seen.add(node);rows=sorted(children.get(node,[]))
        if not rows:
            leaf=int(names[node].rsplit('-',1)[1]);assert names[node]==name(leaf) and leaf not in observed;observed[leaf]=tuple(state);return leaf
        assert not names[node] and [r[0] for r in rows]==([0] if node==root else [0,1])
        result=[]
        for _,child,changes in rows:
            updated=list(state)
            for site,value in changes:assert 0<=site<9 and 0<value<16;updated[site]=value
            result.append(visit(child,updated))
        return result[0] if node==root else tuple(result)
    tree=visit(root,[1]*9);assert seen==set(names) and observed=={leaf:masks(leaf) for leaf in range(8)} and tree in allowed and objective(tree)==(10,3)
    return tree

def no_core():resource.setrlimit(resource.RLIMIT_CORE,(0,0))
def argv_options(flags):
    result=list(LIMITS);keys=result[::2];requested=list(map(str,flags))
    assert len(result)%2==0 and len(set(keys))==len(keys) and len(requested)%2==0
    assert len(set(requested[::2]))==len(requested)//2
    for flag,value in zip(requested[::2],requested[1::2]):
        assert flag in keys;result[2*keys.index(flag)+1]=value
    assert len(set(result[::2]))==len(result)//2
    return result
class Runner:
    def __init__(self,args):self.args=args;self.root=args.artifacts;self.root.mkdir(parents=True,exist_ok=False);self.children=0
    def invoke(self,label,script=None,flags=(),expected=0,check=False,provider=False):
        self.children+=1;folder=self.root/f'{self.children:02d}-{label}';folder.mkdir()
        if provider:command=[str(self.args.provider),'--emit',str(self.root/'inputs')]
        else:
            path=folder/'submission.larch';path.write_text(script,encoding='ascii');command=[str(self.args.larch3),*argv_options(flags),'--script-mode','submission','--script',str(path)]
            if check:command.append('--check')
        (folder/'argv.json').write_text(json.dumps(command,indent=2)+'\n');(folder/'binary.json').write_text(json.dumps(dict(bytes=Path(command[0]).stat().st_size,sha256=hashlib.sha256(Path(command[0]).read_bytes()).hexdigest()),indent=2)+'\n')
        (folder/'environment.json').write_text(json.dumps({k:os.environ.get(k) for k in ('ASAN_OPTIONS','UBSAN_OPTIONS','TSAN_OPTIONS','OGI_SANITIZER_EFFECTIVE')},indent=2)+'\n')
        child=None;started=time.monotonic();timed_out=False
        with (folder/'stdout.bin').open('xb') as stdout,(folder/'stderr.bin').open('xb') as stderr:
            try:
                child=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=stdout,stderr=stderr,start_new_session=True,preexec_fn=no_core);child.wait(timeout=90)
            except subprocess.TimeoutExpired:
                timed_out=True;raise
            finally:
                if child is not None and child.returncode is None:
                    try:os.killpg(child.pid,signal.SIGKILL)
                    except ProcessLookupError:pass
                    child.wait()
                (folder/'result.json').write_text(json.dumps(dict(returncode=None if child is None else child.returncode,direct_child_reaped=child is not None and child.returncode is not None,timed_out=timed_out,seconds=time.monotonic()-started),indent=2)+'\n')
        assert child is not None and child.returncode is not None
        result=subprocess.CompletedProcess(command,child.returncode,(folder/'stdout.bin').read_text(errors='replace'),(folder/'stderr.bin').read_text(errors='replace'))
        assert result.returncode==expected,(label,result.returncode,result.stdout,result.stderr)
        for forbidden in ('ownership imbalance','AddressSanitizer','runtime error:'):assert forbidden not in result.stderr
        print(f'conditional_accumulation_cli child={self.children} label={label} artifacts={folder}',flush=True);return result

def rows(result,command):
    output=[]
    for line in result.stdout.splitlines():
        words=line.split()
        if not words or words[0]!=command:continue
        if command.startswith('rs_conditional_chart_accumulation_'):assert words[1]=='builder',line
        data={}
        for word in words[2:]:
            key,value=word.split('=',1);assert key not in data;data[key]=value
        output.append(data)
    return output
def one(result,command):
    output=rows(result,command);assert len(output)==1,(command,output);return output[0]
def shape(row,keys,prefix):
    assert tuple(row)==tuple(prefix)+tuple(keys),(tuple(row),tuple(prefix)+tuple(keys))
    for k in keys:assert row[k].isdigit() and int(row[k])<=MASK64
def values(row,**expected):
    for k,v in expected.items():assert row[k]==str(v),(k,row,v)
def accumulation(row,status):
    shape(row,FIELDS,('status','scope','mode','bound_authority'))
    values(row,status=status,scope='sampled_mandatory_preserving_conditional',mode='serial',bound_authority='none')
    assert int(row['work_delta'])==sum(int(row[key]) for key in PHASE)
    assert int(row['growth_copy_bytes'])<=int(row['copied_bytes']) and int(row['trace_copy_bytes'])<=int(row['copied_bytes'])
    sampling_zero=('requested_loci','loci_attempted','loci_completed','proposals_attempted','proposals_completed','materialized','whole_duplicates','no_preserving_pairs','sources_staged','sources_published','changed_ports','rebuilt_ports','compiled_nodes_new','compiled_nodes_shared','growth_copy_bytes','trace_copy_bytes','rng_draws')
    if status in ('ready','unconfigured','stale','observed'):
        for key in sampling_zero+('requested_work','work_delta',*PHASE,'attempted','published','stream_committed','cancelled'):values(row,**{key:0})
        values(row,completed=1)
    if status=='initialized':
        for key in sampling_zero:values(row,**{key:0})
        values(row,attempted=1,completed=1,published=0,stream_committed=1,cancelled=0)
    if status=='unconfigured':
        for key in ('configured','current','basis_bank_version','basis_builder_version','initial_rng_state','next_rng_state','draws_per_locus','min_leaves','max_leaves','max_work','cumulative_work','max_classes','tile_classes','max_sources','max_options','max_derivations','batches_committed','loci_committed','proposals_committed','sources_committed','effective_work'):values(row,**{key:0})
def boundary(row,math):
    added=len(math.roster)-2
    values(row,configured=1,current=1,current_bank_version=2+added,current_builder_version=1+added,basis_bank_version=2+added,basis_builder_version=1+added,initial_rng_state=math.seed,next_rng_state=math.random.state,draws_per_locus=8,min_leaves=6,max_leaves=6,max_work=WORK,batches_committed=math.batches,loci_committed=math.loci,proposals_committed=len(math.proposals),sources_committed=added)
def persist_row(row,archive0,restored):
    shape(row,PERSIST,('status','artifact','format','paired_bank'))
    values(row,status='complete',artifact='conditional_accumulation',format=1,paired_bank='required',configured=1,current=1,bytes=len(archive0['raw']),published=1,restored=int(restored))
    saved=archive0['boundary'];values(row,bank_version=saved['basis_bank_version'],builder_version=saved['basis_builder_version'],next_rng_state=saved['next_rng_state'],stream_work=saved['work'],stream_max_work=saved['max_work'])
    assert int(row['work'])==sum(int(row[k]) for k in ('io_work','identity_work','structure_work','rebuild_work','verification_work'))
    if restored:values(row,integrity_checked=1,snapshot_matched=1,mapped_bytes=len(archive0['raw']))
def load(path,label):return f'load(raw,{quote(path)});rs_fold_input({label},raw);drop(raw);'
def setup(inputs):return load(inputs/'carrier.pb','carrier')+'rs_part_bank_begin(bank,carrier,clade("scaffold-leaf-000",6),partitioned);rs_drop(carrier);'+load(inputs/'donor.pb','donor')+'rs_part_bank_add(bank,donor);rs_drop(donor);'
def builder():return f'rs_conditional_chart_builder_begin(builder,bank,2,6,{quote(PLAN)});'
def restore(bank,state):return f'rs_part_bank_restore(bank,{quote(bank)});rs_conditional_chart_accumulation_restore(builder,bank,2,6,{quote(PLAN)},{quote(state)});'
def finish(path):return 'rs_conditional_chart_finish(winner,search);rs_conditional_chart_drop(search);rs_score(winner);'+f'rs_checkpoint(winner,{quote(path)});rs_drop(winner);'
def rejection(result,command):
    assert not rows(result,command) and 'committed_commands=' in result.stderr
    assert 'loaded forbidden ' not in result.stdout

def bank_checkpoint_work_cases(r,bank,state,math,saved):
    """One persistence request, distinct from every retained construction cap.

    The old two-argument row supplies its held formatter key order relationally;
    only the public max_work/work fields acquire numerical expectations here.
    """
    input_bank=Path(bank).read_bytes();input_stream=Path(state).read_bytes()
    root=r.root/'bank-checkpoint-WORK';root.mkdir()
    ordinary=root/'ordinary-default.bank';explicit=root/'explicit-million.bank';clipped=root/'explicit-clipped.bank';after=root/'observed.accumulation'
    declarations=f'const thousand=10*100;const million=thousand*thousand;const request=million;const saved_path={quote(explicit)};const output_path=saved_path;'
    script=declarations+restore(bank,state)+'rs_conditional_chart_accumulation_status(builder);'
    script+=f'rs_part_bank_checkpoint(bank,{quote(ordinary)});rs_conditional_chart_accumulation_status(builder);'
    script+='rs_part_bank_checkpoint(bank,output_path,request+0);rs_conditional_chart_accumulation_status(builder);'
    script+=f'rs_part_bank_checkpoint(bank,{quote(clipped)},{MASK64}-0);rs_conditional_chart_accumulation_status(builder);'
    script+=f'rs_conditional_chart_accumulation_checkpoint(builder,{quote(after)});rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;'
    actual=r.invoke('BANK-explicit-WORK-default-expression-clamp',script)
    checkpoint_rows=rows(actual,'rs_part_bank_checkpoint');assert len(checkpoint_rows)==3
    assert [line.split()[1] for line in actual.stdout.splitlines() if line.split() and line.split()[0]=='rs_part_bank_checkpoint']==['bank']*3
    old_order=tuple(checkpoint_rows[0]);assert 'max_work' in old_order and 'work' in old_order
    for row,effective in zip(checkpoint_rows,(100000000,1000000,WORK)):
        assert tuple(row)==old_order
        assert row['max_work'].isdigit() and row['work'].isdigit()
        assert int(row['max_work'])==effective and 0<int(row['work'])<=effective
    assert 1000000!=saved['config']['construction_max_work']==WORK
    ordinary_bytes=ordinary.read_bytes();assert ordinary_bytes and explicit.read_bytes()==ordinary_bytes and clipped.read_bytes()==ordinary_bytes
    # All source topology/order, construction policy and committed histories
    # remain unchanged, independently of the three persistence allowances.
    observations=rows(actual,'rs_conditional_chart_accumulation_status');assert len(observations)==4
    for row in observations:
        accumulation(row,'ready');boundary(row,math)
        for printed,key in (('cumulative_work','work'),('max_work','max_work'),('max_classes','max_classes'),('tile_classes','tile_classes'),('max_sources','max_sources'),('max_options','max_options'),('max_derivations','max_derivations')):values(row,**{printed:saved['boundary'][key]})
    unchanged=archive(after,math);assert unchanged['raw']==saved['raw']
    persist_row(one(actual,'rs_conditional_chart_accumulation_checkpoint'),unchanged,False)
    forbidden='load(forbidden,"must-never-open.pb");'
    for allowance in (0,1):
        folder=root/f'exhausted-{allowance}';folder.mkdir();destination=folder/'must-not-publish.bank'
        script=restore(bank,state)+'rs_conditional_chart_accumulation_status(builder);'+f'rs_part_bank_checkpoint(bank,{quote(destination)},{allowance});'+forbidden
        actual=r.invoke('BANK-explicit-WORK-exhausted-'+str(allowance),script,expected=1)
        rejection(actual,'rs_part_bank_checkpoint');assert 'committed_commands=3;' in actual.stderr
        persist_row(one(actual,'rs_conditional_chart_accumulation_restore'),saved,True)
        observation=one(actual,'rs_conditional_chart_accumulation_status');accumulation(observation,'ready');boundary(observation,math)
        # Native may create and clean an owned temporary before exhausting its
        # allowance. Only final publication and surviving owned files are barred.
        assert not destination.exists() and list(folder.iterdir())==[]
    check_folder=root/'check-only';check_folder.mkdir();check_path=check_folder/'no-native-effects.bank'
    constants=f'const path={quote(check_path)};const continuation={quote(check_folder/"reserved-continuation")};const accumulation={quote(check_folder/"reserved-accumulation")};const million=1000*1000;'
    # Bare third-argument policy words retain priority even when their names
    # exist as earlier PATH constants; composed expressions use normal typing.
    check_script=constants+'rs_part_bank_checkpoint(bank,path);rs_part_bank_checkpoint(bank,path,continuation);rs_part_bank_checkpoint(bank,path,accumulation);rs_part_bank_checkpoint(bank,path,million+0);'
    actual=r.invoke('BANK-old-default-reserved-policies-explicit-check',check_script,check=True)
    assert not rows(actual,'rs_part_bank_checkpoint') and list(check_folder.iterdir())==[]
    negative=[
        ('wrong-type-composed-policy-name','rs_part_bank_checkpoint(bank,path,continuation+0);'),
        ('future-NUM','rs_part_bank_checkpoint(bank,path,later+0);const later=1000000;'),
        ('overflow',f'rs_part_bank_checkpoint(bank,path,{MASK64}+1);'),
        ('policy-plus-WORK-arity','rs_part_bank_checkpoint(bank,path,continuation,million);'),
        ('four-numeric-arity','rs_part_bank_checkpoint(bank,path,million,1);'),
    ]
    for label,command in negative:
        actual=r.invoke('BANK-WORK-whole-submission-'+label,'help;'+constants+command+forbidden,expected=1)
        assert not actual.stdout and 'committed_commands=0;' in actual.stderr and list(check_folder.iterdir())==[]
    assert Path(bank).read_bytes()==input_bank and Path(state).read_bytes()==input_stream

def run(args):
    r=Runner(args);inputs=r.root/'inputs';inputs.mkdir();r.invoke('provider',provider=True)
    coordinates={int(a):int(b) for a,b in (line.split() for line in (inputs/'carrier-coordinates.txt').read_text().splitlines())}
    math=Math(coordinates);initial=Math(coordinates);sampled=math.advance(4)
    assert len(sampled)==32 and sum(row['duplicate'] for row in sampled)>=20 and math.random.draws==32
    assert any(not row['duplicate'] and row['total']==10 for row in sampled) and any(not row['duplicate'] and row['total']>10 for row in sampled)
    bank=r.root/'current.bank';oldbank=r.root/'old.bank';state=r.root/'current.accumulation';oldstate=r.root/'begin.accumulation';ordinary=r.root/'ordinary.builder';oldout=r.root/'old.pb';newout=r.root/'new.pb'
    constants=f'const seed=2-2;const draws=2*4;const lo=1+1;const hi=lo*3;const fuel=1000*1000000;const marked={quote(PLAN)};const saved={quote(state)};'
    script=constants+setup(inputs)+builder()+'rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_search(search,builder,10000,100);'
    script+=f'rs_part_bank_checkpoint(bank,{quote(oldbank)});rs_conditional_chart_accumulation_begin(builder,seed,draws,hi,hi,fuel);rs_conditional_chart_accumulation_next(builder,0);rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_accumulation_checkpoint(builder,{quote(oldstate)});'
    script+='rs_conditional_chart_accumulation_next(builder,1+3);rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_status(search);'
    script+=f'rs_part_bank_checkpoint(bank,{quote(bank)});rs_conditional_chart_accumulation_checkpoint(builder,saved);rs_conditional_chart_builder_checkpoint(builder,{quote(ordinary)});'
    script+=f'rs_conditional_chart_advance_parallel(search,{MASK64},4);'+finish(oldout)
    script+='rs_conditional_chart_search(search,builder,10000,100);rs_conditional_chart_advance_parallel(search,1,4);rs_conditional_chart_advance_parallel(search,1,4);'+f'rs_conditional_chart_advance_parallel(search,{MASK64},4);'+finish(newout)
    script+='rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;'
    actual=r.invoke('five-forms-source-retirement-old-new-search',script);assert not actual.stderr
    start=one(actual,'rs_conditional_chart_accumulation_begin');accumulation(start,'initialized');boundary(start,initial);values(start,requested_work=WORK,effective_work=WORK,attempted=1,completed=1,published=0,stream_committed=1)
    observations=rows(actual,'rs_conditional_chart_accumulation_status');assert len(observations)==3
    accumulation(observations[0],'unconfigured');values(observations[0],configured=0,current=0,current_bank_version=2,current_builder_version=1,next_rng_state=0,cumulative_work=0,attempted=0,work_delta=0)
    for row in (observations[1],):accumulation(row,'ready');boundary(row,initial);values(row,attempted=0,work_delta=0,published=0,stream_committed=0)
    next_rows=rows(actual,'rs_conditional_chart_accumulation_next');assert len(next_rows)==2
    accumulation(next_rows[0],'observed');boundary(next_rows[0],initial);values(next_rows[0],attempted=0,completed=1,work_delta=0,rng_draws=0,stream_committed=0)
    next0=next_rows[1];accumulation(next0,'locus_limit');boundary(next0,math)
    values(next0,requested_work=0,effective_work=WORK,requested_loci=4,loci_attempted=4,loci_completed=4,proposals_attempted=32,proposals_completed=32,materialized=32,whole_duplicates=sum(row['duplicate'] for row in sampled),sources_staged=len(math.roster)-2,sources_published=len(math.roster)-2,attempted_rng_state=math.random.state,rng_draws=32,attempted=1,completed=1,published=1,stream_committed=1,cancelled=0)
    assert int(next0['cumulative_work'])==int(start['cumulative_work'])+int(next0['work_delta'])
    accumulation(observations[2],'ready');boundary(observations[2],math);values(observations[2],work_delta=0,attempted=0)
    saved=archive(state,math);begin_saved=archive(oldstate,initial)
    for row,arch in ((start,begin_saved),(next_rows[0],begin_saved),(observations[1],begin_saved),(next0,saved),(observations[2],saved)):
        for printed,key in (('cumulative_work','work'),('max_work','max_work'),('max_classes','max_classes'),('tile_classes','tile_classes'),('max_sources','max_sources'),('max_options','max_options'),('max_derivations','max_derivations')):values(row,**{printed:arch['boundary'][key]})
    saves=rows(actual,'rs_conditional_chart_accumulation_checkpoint');assert len(saves)==2
    persist_row(saves[0],begin_saved,False);persist_row(saves[1],saved,False)
    old_sections,_,_=framed(ordinary.read_bytes(),b'L3CCBL2\0',4,b'L3CCBE2\0',version=2)
    snapshot(old_sections[2],math,compact=True)
    assert all(old_sections[tag]==saved['sections'][tag] for tag in (1,3,4))
    owned(oldout,initial.language());owned(newout,math.language())
    old_status=one(actual,'rs_conditional_chart_status');values(old_status,version=1,completed=0,optimal=0)
    for row in rows(actual,'rs_conditional_chart_parallel_runtime'):
        shape(row,RUNTIME,('scope','mode'));values(row,scope='same_prefix_class_tiles',workers_requested=4,completed=1)
        assert int(row['succeeded'])+int(row['failed'])==int(row['submitted'])
    finish_rows=rows(actual,'rs_conditional_chart_finish');assert len(finish_rows)==2
    for row in finish_rows:values(row,total=10,ua=3,completed=1,optimal=1)
    copy=r.root/'restored.accumulation';suffix=r.root/'suffix.accumulation'
    actual=r.invoke('fresh-pair-reload-completed-boundary',restore(bank,state)+'rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_accumulation_next(builder,0);'+f'rs_conditional_chart_accumulation_checkpoint(builder,{quote(copy)});rs_conditional_chart_accumulation_next(builder,1);rs_conditional_chart_accumulation_checkpoint(builder,{quote(suffix)});rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;')
    persist_row(one(actual,'rs_conditional_chart_accumulation_restore'),saved,True);boundary(one(actual,'rs_conditional_chart_accumulation_status'),math)
    cloned=archive(copy,math);assert cloned['raw']==saved['raw']
    after=Math(coordinates);after.advance(4);suffix_rows=after.advance(1);suffix_archive=archive(suffix,after)
    continued=rows(actual,'rs_conditional_chart_accumulation_next')[1];accumulation(continued,'locus_limit');boundary(continued,after);values(continued,initial_rng_state=0,whole_duplicates=8,sources_published=0,published=0,stream_committed=1,rng_draws=after.random.draws-math.random.draws);assert all(row['duplicate'] for row in suffix_rows)
    assert suffix_archive['boundary']['work']>=saved['boundary']['work']
    # Archive failures are separately invoked so native prefix semantics remain
    # observable and each failed receiver has no later dispatch authority.
    forbidden='load(forbidden,"must-never-open.pb");'
    actual=r.invoke('mixed-pair',restore(oldbank,state)+forbidden,expected=1);rejection(actual,'rs_conditional_chart_accumulation_restore')
    for index,flag in enumerate(('--controller-bytes','--merge-bytes','--score-bytes','--output-bytes','--max-node-site-work')):
        value=(32*MIB+4096 if index<2 else 16*MIB+4096) if index<4 else WORK-1
        if flag=='--merge-bytes':
            actual=r.invoke('unrelated-merge-option',restore(bank,state)+'rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_accumulation_next(builder,0);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;',flags=(flag,value))
            persist_row(one(actual,'rs_conditional_chart_accumulation_restore'),saved,True)
            status=one(actual,'rs_conditional_chart_accumulation_status');accumulation(status,'ready');boundary(status,math)
            zero=one(actual,'rs_conditional_chart_accumulation_next');accumulation(zero,'observed');boundary(zero,math)
            for row in (status,zero):
                for printed,key in (('cumulative_work','work'),('max_work','max_work'),('max_classes','max_classes'),('tile_classes','tile_classes'),('max_sources','max_sources'),('max_options','max_options'),('max_derivations','max_derivations')):values(row,**{printed:saved['boundary'][key]})
        else:
            actual=r.invoke('frozen-policy-'+str(index),restore(bank,state)+forbidden,flags=(flag,value),expected=1);rejection(actual,'rs_conditional_chart_accumulation_restore')
    original=state.read_bytes();actual=r.invoke('checkpoint-no-replace',restore(bank,state)+f'rs_conditional_chart_accumulation_checkpoint(builder,{quote(state)});'+forbidden,expected=1);rejection(actual,'rs_conditional_chart_accumulation_checkpoint');assert state.read_bytes()==original
    mutations=[]
    def mutate(label,offset,value,seal=True):
        data=bytearray(original);struct.pack_into('<Q',data,offset,value)
        if seal:struct.pack_into('<QQ',data,len(data)-24,len(data)-24,fnv(data[:-24]))
        mutations.append((label,bytes(data)))
    mutate('header-version',8,2);mutate('section-order',saved['tags'][2],1);mutate('length-overflow',saved['tags'][3]+8,MASK64)
    mutate('config-zero-tile',saved['offsets'][1]+7*8,0);mutate('domain-limit',saved['offsets'][1]+11*8,32*MIB+1)
    mutate('alias-class',saved['offsets'][2]+16,0);mutate('mandatory-role',saved['plans'][0]+16,1);mutate('logical-member',saved['plans'][1]+72,7)
    mutate('grammar-record-count',saved['offsets'][4]+24,struct.unpack_from('<Q',original,saved['offsets'][4]+24)[0]+1)
    changed=bytearray(original);a,b=saved['annotation_leaves'];left,right=struct.unpack_from('<Q',original,a)[0],struct.unpack_from('<Q',original,b)[0];assert left!=right
    struct.pack_into('<Q',changed,a,right);struct.pack_into('<Q',changed,b,left);struct.pack_into('<QQ',changed,len(changed)-24,len(changed)-24,fnv(changed[:-24]));mutations.append(('annotated-logical-leaf-order',bytes(changed)))
    changed=bytearray(original);a,b=saved['fragments'][0]+16,saved['fragments'][4]+16;assert original[a:a+32]!=original[b:b+32]
    changed[a:a+32],changed[b:b+32]=original[b:b+32],original[a:a+32];struct.pack_into('<QQ',changed,len(changed)-24,len(changed)-24,fnv(changed[:-24]));mutations.append(('fragment-shapes-same-aggregate',bytes(changed)))
    for key,value in (('basis_bank_version',saved['boundary']['basis_bank_version']+1),('max_work',WORK+1),('work',saved['boundary']['work']+1),('max_classes',0),('max_sources',65),('bank_controller_limit_bytes',32*MIB+1),('sources_committed',saved['boundary']['sources_committed']+1)):
        mutate('boundary-'+key,saved['scalar']+8*SCALAR.index(key),value)
    # Same-size source blocks are reordered with a fresh integrity checksum;
    # hashes and source counts cannot authorize a changed ordered BANK pair.
    spans=saved['tree_spans'];a,b=spans[0],spans[1];assert a[1]-a[0]==b[1]-b[0]
    changed=bytearray(original);changed[a[0]:a[1]],changed[b[0]:b[1]]=original[b[0]:b[1]],original[a[0]:a[1]];struct.pack_into('<QQ',changed,len(changed)-24,len(changed)-24,fnv(changed[:-24]));mutations.append(('same-count-source-order',bytes(changed)))
    mutations.extend((('truncated',original[:-1]),('trailing',original+b'\0'),('unsealed-payload',original[:saved['offsets'][1]]+bytes([original[saved['offsets'][1]]^1])+original[saved['offsets'][1]+1:])))
    for label,data in mutations:
        bad=r.root/(label+'.accumulation');bad.write_bytes(data);actual=r.invoke('reject-'+label,restore(bank,bad)+forbidden,expected=1);rejection(actual,'rs_conditional_chart_accumulation_restore');assert bad.read_bytes()==data
    # Five authored forms, expression roles and earlier typed PATH/PLAN names
    # are checked as one full-generation submission before any effect occurs.
    valid='const z=2-2;const n=2*4;const lo=1+1;const hi=lo*3;const fuel=1000*1000000;'+f'const path={quote(state)};const marked={quote(PLAN)};'
    valid+='rs_conditional_chart_accumulation_begin(b,z,n,hi,hi,fuel);rs_conditional_chart_accumulation_next(b,z);rs_conditional_chart_accumulation_status(b);rs_conditional_chart_accumulation_checkpoint(b,path);rs_conditional_chart_accumulation_restore(c,bank,lo,hi,marked,path);'
    r.invoke('all-five-check-current-declarations',valid+' '*5000,check=True)
    bad_commands=[
        'rs_conditional_chart_accumulation_begin(b,0,0,6,6,1);',
        'rs_conditional_chart_accumulation_begin(b,0,65,6,6,1);',
        'rs_conditional_chart_accumulation_begin(b,0,8,7,6,1);',
        'rs_conditional_chart_accumulation_begin("b",0,8,6,6,1);',
        'rs_conditional_chart_accumulation_next(b,0,1);',
        'rs_conditional_chart_accumulation_status(b,1);',
        'rs_conditional_chart_accumulation_checkpoint(b,1);',
        'rs_conditional_chart_accumulation_restore(b,bank,2,6,"M:1,O:bad",path);',
        'rs_conditional_chart_accumulation_restore(b,bank,2,6,missing,path);',
        'rs_conditional_chart_accumulation_checkpoint(b,path+path);',
        'rs_conditional_chart_accumulation_next(b,18446744073709551615+1);',
    ]
    for i,bad in enumerate(bad_commands):
        result=r.invoke('whole-submission-grammar-'+str(i),'help;'+valid+bad+forbidden,expected=1);assert not result.stdout and 'committed_commands=0;' in result.stderr
    # A zero numeric WORK request passes authored syntax, then fails admitted
    # native BEGIN without publishing configured state or a successful row.
    result=r.invoke('zero-WORK-native-prefix',setup(inputs)+builder()+'rs_conditional_chart_accumulation_begin(builder,0,8,6,6,0);'+forbidden,expected=1);rejection(result,'rs_conditional_chart_accumulation_begin')
    rejected_seed=(-GAMMA)&MASK64;reject_math=Math(coordinates,rejected_seed);reject_math.advance(4);assert reject_math.random.draws==33
    result=r.invoke('rejected-raw-RNG-zero',setup(inputs)+builder()+f'rs_conditional_chart_accumulation_begin(builder,{rejected_seed},8,6,6,{WORK});rs_conditional_chart_accumulation_next(builder,4);rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;')
    rr=one(result,'rs_conditional_chart_accumulation_next');accumulation(rr,'locus_limit');boundary(rr,reject_math);values(rr,rng_draws=33,initial_rng_state=rejected_seed)
    assert r.children==1+1+1+1+5+1+len(mutations)+1+len(bad_commands)+1+1
    original_children=r.children;assert original_children==46
    bank_checkpoint_work_cases(r,bank,state,math,saved);assert r.children==original_children+9
    (r.root/'summary.json').write_text(json.dumps(dict(status='PASS',children=r.children,original_children=original_children,explicit_BANK_WORK_children=9,all_children_reaped=True,source_blind_original=True,fixture_sites=9,fixture_classes=5,seed_total=10,seed_ua=3,seed0_raw_draws=32,rejection_seed_raw_draws=33,words=len(math.language()),forced_gain=False,forced_timing=False),indent=2)+'\n')
    print(f'conditional355_cli children={r.children} words={len(math.language())}:PASS',flush=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True);parser.add_argument('--provider',type=Path,required=True);parser.add_argument('--artifacts',type=Path)
    args=parser.parse_args();args.larch3=args.larch3.resolve(strict=True);args.provider=args.provider.resolve(strict=True)
    if args.artifacts is None:args.artifacts=Path(tempfile.mkdtemp(prefix='ogi-conditional355-cli-parent-'))/'artifacts'
    run(args)
