#!/usr/bin/env python3
"""Source-blind App358 path/canonical/RNG/whole-observation CLI originals.

Root alone executes. _fields is held protobuf transport. No native expected
score/trajectory packet, producer context, key or move list supplies truth.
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
MASK64=(1<<64)-1
WEIGHTS=(3,11,5,7,2,1,5,17)
REFS=(0,1,3,0,0,0,0,3)
REFERENCE=bytes(b'ACGT'[r] for r,w in zip(REFS,WEIGHTS) for _ in range(w))
NAMES=tuple(f'descent358-leaf-{leaf:03d}' for leaf in range(32))
LIMITS=('--memory-bytes',str(128*MIB),'--aggregate-bytes',str(512*MIB),
 '--controller-bytes',str(16*MIB),'--score-bytes',str(16*MIB),'--output-bytes',str(16*MIB),
 '--merge-bytes',str(16*MIB),'--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
 '--max-node-site-work','1000000000','--tile-sites','3')

def nodes(t,path=()):
    yield path,t
    if not isinstance(t,int):yield from nodes(t[0],path+(0,));yield from nodes(t[1],path+(1,))
def at(t,path):
    for side in path:t=t[side]
    return t
def replace(t,path,value):
    if not path:return value
    rows=list(t);rows[path[0]]=replace(rows[path[0]],path[1:],value);return tuple(rows)
def literal():
    local=(((0,1),(2,3)),(4,5));outside=[7]+[(8+2*i,9+2*i) for i in range(12)]
    while len(outside)>1:outside=[(outside[i],outside[i+1]) if i+1<len(outside) else outside[i] for i in range(0,len(outside),2)]
    return ((local,6),outside[0])
BASE=literal()
def masks(leaf,p,flat):
    local=leaf<6
    if p==0:return 1 if local and flat else 2 if leaf%2 else 1
    if p==1:return 1 if local and flat else 1 if leaf%2 else 2
    if p==2:return 3 if local else (3,5,10,15)[(leaf-6)%4]
    if p==3:return 1
    if p==4:return 1 if local else 2
    if p==5:return 1 if local else 2 if leaf%2 else 1
    if p==6:return 2 if local else 8
    assert p==7;return 8
def costs(t,p,flat):
    if isinstance(t,int):return tuple(0 if masks(t,p,flat)&(1<<s) else 10**8 for s in range(4))
    a,b=costs(t[0],p,flat),costs(t[1],p,flat)
    return tuple(min(a[x]+(x!=s) for x in range(4))+min(b[x]+(x!=s) for x in range(4)) for s in range(4))
def score(t,flat):
    total=ua=0
    for p,(r,w) in enumerate(zip(REFS,WEIGHTS)):
        row=costs(t,p,flat);adjust=int(row[r]!=min(row));closed=min(x+(s!=r) for s,x in enumerate(row));assert closed==min(row)+adjust
        total+=closed*w;ua+=adjust*w
    return total,ua
def pairs(local):
    # Canonical IDs refer to the current PRE-CUT topology, with compact sorted
    # leaves and ordered postorder internals. Targets retain that identity.
    ids={};leaves=sorted(n for _,n in nodes(local) if isinstance(n,int));next_id=len(leaves)
    for path,node in nodes(local):
        if isinstance(node,int):ids[path]=leaves.index(node)
    def post(t,path=()):
        nonlocal next_id
        if isinstance(t,int):return
        post(t[0],path+(0,));post(t[1],path+(1,));ids[path]=next_id;next_id+=1
    post(local);result=[]
    for path,cut in nodes(local):
        if not path:continue
        parent=path[:-1];sibling=parent+(1-path[-1],);residual=replace(local,parent,at(local,sibling));survivors={}
        for old,node in nodes(local):
            if old[:len(path)]==path or old==parent:continue
            new=parent+old[len(sibling):] if old[:len(sibling)]==sibling else old
            expected=replace(node,parent[len(old):],at(local,sibling)) if parent[:len(old)]==old else node
            assert at(residual,new)==expected;survivors[old]=new
        assert len(survivors)==len(set(survivors.values())) and set(survivors.values())=={p for p,_ in nodes(residual)}
        for target,new in survivors.items():
            if target==sibling:continue
            result.append((ids[path],ids[target],replace(residual,new,(at(residual,new),cut)),not new))
    return sorted(result,key=lambda row:row[:2])
class Random:
    def __init__(self,state):self.state=state;self.draws=0
    def ordinal(self,bound):
        assert bound
        if bound==1:return 0
        threshold=(-bound&MASK64)%bound
        while True:
            self.state=(self.state+0x9e3779b97f4a7c15)&MASK64;x=self.state
            x=((x^(x>>30))*0xbf58476d1ce4e5b9)&MASK64;x=((x^(x>>27))*0x94d049bb133111eb)&MASK64;x^=x>>31;self.draws+=1
            if x>=threshold:return x%bound
class Oracle:
    def __init__(self,flat,seed=19,starts=4):
        self.flat=flat;self.seed=score(BASE,flat);self.best=BASE;self.optimum=self.seed;self.best_donor=MASK64
        self.donors=[];self.rows=[];self.records=[];self.keys=set();rng=Random(seed);seen_starts={}
        self.sweeps=self.steps=self.moves=self.plateaus=self.start_duplicates=self.endpoint_duplicates=0
        assert len(pairs(BASE[0][0]))==68 and sum(row[3] for row in pairs(BASE[0][0]))==8
        for start in range(starts):
            local=BASE[0][0];initial=rng.state;draws=rng.draws
            if start:
                legal=pairs(local);local=legal[rng.ordinal(len(legal))][2]
            start_key=local;self.keys.add(local);duplicate_of=seen_starts.get(start_key,MASK64)
            row=dict(ordinal=start,duplicate_of=duplicate_of,initial_rng_state=initial,attempted_rng_state=rng.state,
                     next_rng_state=rng.state,rng_draws=rng.draws-draws,perturbations=int(start>0),sweeps=0,
                     moves_scored=0,strict_steps=0,donor=MASK64,attempted=1,start_duplicate=int(duplicate_of!=MASK64),
                     endpoint_duplicate=0,verified=1,completed=1,plateau=1,no_eligible=0,stop='none')
            if duplicate_of!=MASK64:
                local=self.rows[duplicate_of][0][0];row['endpoint_duplicate']=1;self.start_duplicates+=1
            else:
                seen_starts[start_key]=start
                for _ in range(3):
                    current=score(replace(BASE,(0,0),local),flat);best=current;chosen=local;legal=pairs(local)
                    row['sweeps']+=1;row['moves_scored']+=len(legal)
                    for _,_,candidate,_ in legal:
                        value=score(replace(BASE,(0,0),candidate),flat)
                        if value[0]<best[0]:best=value;chosen=candidate
                    if chosen==local:self.plateaus+=1;break
                    local=chosen;self.keys.add(local);row['strict_steps']+=1
                else:raise AssertionError('literal trajectory did not plateau within default3')
            whole=replace(BASE,(0,0),local);self.rows.append(whole)
            if local==BASE[0][0]:row['endpoint_duplicate']=1
            elif whole in self.donors:row['endpoint_duplicate']=1;row['donor']=self.donors.index(whole)
            else:row['donor']=len(self.donors);self.donors.append(whole)
            self.endpoint_duplicates+=row['endpoint_duplicate'];self.sweeps+=row['sweeps'];self.moves+=row['moves_scored'];self.steps+=row['strict_steps']
            value=score(whole,flat);row.update(contextual_total=value[0],total=value[0],ua=value[1]);self.records.append(row)
            if value[0]<self.optimum[0]:self.best=whole;self.optimum=value;self.best_donor=row['donor']
        self.rng=rng.state;self.draws=rng.draws
        if flat:assert self.optimum==self.seed and self.best==BASE and self.donors
        else:assert self.optimum[0]+28==self.seed[0]

def decode(data,flat):
    names={};edges=[];reference=identity=None
    for field,payload in FIELDS(data):
        if field==4:assert reference is None;reference=payload
        elif field==3:assert identity is None;identity=payload
        elif field==2:
            entries=list(FIELDS(payload));assert len(entries)==len(dict(entries));row=dict(entries);assert row[1] not in names;names[row[1]]=row.get(2,b'').decode()
        elif field==1:
            row={};changes=[]
            for key,value in FIELDS(payload):
                if key==5:
                    mutation=dict(FIELDS(value));alleles=mutation[3];alleles=[alleles] if isinstance(alleles,int) else list(alleles)
                    assert alleles and all(0<=s<4 for s in alleles) and len(alleles)==len(set(alleles))
                    changes.append((mutation[1]-1,sum(1<<s for s in alleles)))
                else:assert key not in row;row[key]=value
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference==REFERENCE and identity==('descent358-'+('flat' if flat else 'strict')+'-allpatterns-v1').encode()
    children={};incoming=set()
    for parent,child,side,changes in edges:
        assert parent in names and child in names and parent!=child and child not in incoming
        assert len(changes)==len(dict(changes)) and all(0<=s<len(REFERENCE) and 0<m<16 for s,m in changes)
        children.setdefault(parent,[]).append((side,child,changes));incoming.add(child)
    roots=set(names)-incoming;assert len(roots)==1;root,=roots;seen=set();observed={}
    def visit(node,state):
        assert node not in seen;seen.add(node);rows=sorted(children.get(node,()))
        if not rows:
            assert names[node] in NAMES and names[node] not in observed;observed[names[node]]=tuple(state);return NAMES.index(names[node])
        assert not names[node] and [x[0] for x in rows]==([0] if node==root else [0,1]);out=[]
        for _,child,changes in rows:
            current=list(state)
            for site,value in changes:current[site]=value
            out.append(visit(child,current))
        return out[0] if node==root else tuple(out)
    result=visit(root,[1<<b'ACGT'.index(c) for c in REFERENCE]);expected={name:tuple(masks(i,p,flat) for p,w in enumerate(WEIGHTS) for _ in range(w)) for i,name in enumerate(NAMES)}
    assert seen==set(names) and observed==expected and len(edges)+1==len(names)==64;return result
def rows(output,tag):
    result=[]
    for line in output.splitlines():
        if line.startswith(tag+' '):
            entries=[word.split('=',1) for word in line.split() if '=' in word];assert len(entries)==len(dict(entries));result.append(dict(entries))
    return result
def one(output,tag):
    result=rows(output,tag);assert len(result)==1,(tag,result,output);return result[0]
def values(row,**expected):
    for key,value in expected.items():assert row[key]==str(value),(key,value,row)
def quote(value):return json.dumps(str(value))
def load(path,name):return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'
class Runner:
    def __init__(self,args,root):self.args=args;self.root=root;self.children=0
    def invoke(self,label,program,storage,workers,expected=0):
        self.children+=1;folder=self.root/f'child-{self.children:02d}-{label}';folder.mkdir();(folder/'input.larch').write_text(program)
        command=[str(self.args.larch3),*LIMITS,'--workers',str(workers),'--storage',storage];(folder/'argv.json').write_text(json.dumps(command)+'\n')
        with (folder/'stdout').open('w') as out,(folder/'stderr').open('w') as err:result=subprocess.run(command,input=program,text=True,stdout=out,stderr=err,timeout=240)
        result.stdout=(folder/'stdout').read_text(errors='replace');result.stderr=(folder/'stderr').read_text(errors='replace')
        assert result.returncode==expected,(label,result.returncode,result.stdout,result.stderr)
        if not expected:assert not result.stderr,(label,result.stderr)
        print(f'descent358_cli_child={self.children} label={label} exit={result.returncode}',flush=True);return result
def setup(inputs,flat):
    stem='flat' if flat else 'strict'
    return (load(inputs/(stem+'.pb'),'carrier')+'rs_part_bank_begin(bank,carrier,clade("descent358-leaf-008",2),partitioned);'+
            load(inputs/(stem+'-donor.pb'),'outside')+'rs_part_bank_add_chart(bank,outside,32,32);rs_drop(outside);'+
            'rs_conditional_chart_builder_begin(builder,bank,6,7,"M:1,M:2");')
def good(r,folder,inputs,flat,storage,workers):
    starts=3 if workers==4 else 4;seed=73 if storage=='cdra' else 19
    truth=Oracle(flat,seed=seed,starts=starts);best=folder/'best.pb';old=folder/'old.pb'
    program=setup(inputs,flat)+'rs_conditional_chart_search(old,builder,10000,100);rs_conditional_chart_status(old);'
    program+='rs_conditional_chart_accumulation_begin(builder,123,1,6,6,1000000000);rs_conditional_chart_accumulation_status(builder);'
    program+=f'rs_locus_search(best,carrier,builder,clade("descent358-leaf-000",7),0,{seed},{starts});'
    program+='rs_conditional_chart_accumulation_status(builder);rs_conditional_chart_status(old);rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'
    program+='rs_conditional_chart_finish(previous,old);rs_conditional_chart_drop(old);'
    program+=f'rs_score(best);rs_checkpoint(best,{quote(best)});rs_drop(best);rs_score(previous);rs_checkpoint(previous,{quote(old)});rs_drop(previous);objects;'
    result=r.invoke(f'produce-{int(flat)}-{storage}-{workers}',program,storage,workers)
    row=one(result.stdout,'rs_locus_search')
    values(row,status='complete',scope='fixed_context_local_multistart',stop='none',stop_error='none',
           anchor_leaves=7,slot=0,part_leaves=6,local_nodes=11,classes=7 if flat else 8,sites=51,moves=68,
           starts=starts,max_sweeps=3,perturbations=1,max_keys=128,max_donors=8,
           baseline_total=truth.seed[0],baseline_ua=truth.seed[1],identity_total=truth.seed[0],
           total=truth.optimum[0],ua=truth.optimum[1],seed_verified=1,prepared=1,retained=1,
           retained_is_seed=int(flat),completed=1,improved=int(not flat),no_eligible=0,
           initial_rng_state=seed,attempted_rng_state=truth.rng,next_rng_state=truth.rng,rng_draws=truth.draws,
           starts_attempted=starts,starts_finished=starts,start_duplicates=truth.start_duplicates,endpoint_duplicates=truth.endpoint_duplicates,
           sweeps_attempted=truth.sweeps,sweeps_completed=truth.sweeps,strict_steps=truth.steps,plateaus=truth.plateaus,
           moves_scored=truth.moves,keys=len(truth.keys),donors=len(truth.donors),best_donor=truth.best_donor,
           endpoint_materializations=len(truth.donors),endpoint_verifications=len(truth.donors),
           bank_before_donors=1,bank_after_donors=1+len(truth.donors),donors_published=len(truth.donors),
           published=1,domains_committed=1,cancelled=0)
    start_rows=rows(result.stdout,'rs_locus_search_start');assert len(start_rows)==starts
    for actual,expected in zip(start_rows,truth.records):values(actual,**expected)
    assert int(row['bank_after_version'])>int(row['bank_before_version']) and int(row['builder_after_version'])>int(row['builder_before_version'])
    assert int(row['work'])==sum(int(row[key]) for key in ('selector_work','context_work','preparation_work','search_work','bank_work','builder_work'))
    assert int(row['local_work'])==sum(int(row[key]) for key in ('seed_work','start_work','sweep_work','key_work','publication_work'))
    assert 0<int(row['local_work'])<=int(row['search_work'])<=int(row['work'])<=int(row['max_work'])
    assert 0<int(row['key_bytes'])<=int(row['key_peak_bytes'])<=int(row['control_peak_bytes'])
    assert int(row['topology_work'])<=int(row['start_work'])
    for prefix in ('context_owner','local_owner','scratch','control','output','bank_controller','domain','query'):
        assert 0<=int(row[prefix+'_current_bytes'])<=int(row[prefix+'_peak_bytes'])<=int(row[prefix+'_limit_bytes'])
    for prefix in ('context_owner','local_owner','scratch','control','query'):assert int(row[prefix+'_current_bytes'])==0
    assert decode(best.read_bytes(),flat)==truth.best and decode(old.read_bytes(),flat)==BASE
    scores=rows(result.stdout,'rs_score');assert len(scores)==2;values(scores[0],total=truth.optimum[0],ua=truth.optimum[1]);values(scores[1],total=truth.seed[0],ua=truth.seed[1])
    statuses=rows(result.stdout,'rs_conditional_chart_status');assert len(statuses)==2
    for key in ('version','work','prefixes_completed'):assert statuses[0][key]==statuses[1][key]
    streams=rows(result.stdout,'rs_conditional_chart_accumulation_status');assert len(streams)==2
    for key in ('next_rng_state','cumulative_work','batches_committed','sources_committed'):assert streams[0][key]==streams[1][key]
    values(one(result.stdout,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    result=r.invoke(f'reload-{int(flat)}-{storage}-{workers}',load(best,'best')+'rs_score(best);rs_drop(best);'+load(old,'previous')+'rs_score(previous);rs_drop(previous);objects;',storage,workers)
    scores=rows(result.stdout,'rs_score');assert len(scores)==2;values(scores[0],total=truth.optimum[0],ua=truth.optimum[1]);values(scores[1],total=truth.seed[0],ua=truth.seed[1])
    values(one(result.stdout,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
def negatives(r,root,inputs):
    for label,command,category,reason,committed in (
        ('missing-anchor','rs_locus_search(forbidden,carrier,builder,clade("missing",7),0,19,4);',5,
         'RS part descendant name is absent from the carrier',10),
        ('mirror-backing',load(inputs/'strict.pb','mirror')+'rs_locus_search(forbidden,mirror,builder,clade("descent358-leaf-000",7),0,19,4);',6,
         'RS local search SOURCE must be the current BANK carrier',13)):
        path=root/(label+'.pb');result=r.invoke(label,setup(inputs,False)+command+f'rs_checkpoint(forbidden,{quote(path)});','chain',1,1)
        assert not rows(result.stdout,'rs_locus_search') and not rows(result.stdout,'rs_locus_search_start') and not path.exists()
        assert reason in result.stderr and f'(code {category},' in result.stderr,(label,result.stderr)
        assert f'committed_commands={committed};' in result.stderr,(label,result.stderr)
        assert 'aggregate reserved limits exceed cap' not in result.stderr and '(code 4,' not in result.stderr,(label,result.stderr)
    path=root/'malformed.pb';result=r.invoke('malformed-whole-submission','help;'+setup(inputs,False)+'rs_locus_search(forbidden,carrier,builder,clade("x",7),0,19);'+f'rs_checkpoint(forbidden,{quote(path)});','chain',4,1)
    assert not result.stdout and not path.exists() and 'committed_commands=0;' in result.stderr
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True);parser.add_argument('--fixture',type=Path,required=True);parser.add_argument('--helpers',type=Path,required=True);args=parser.parse_args()
    sys.path.insert(0,str(args.helpers));global FIELDS
    from rs_scaffold_oracle import _fields as FIELDS
    root=Path(tempfile.mkdtemp(prefix='ogi-descent358-cli-'));r=Runner(args,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:made=subprocess.run([str(args.fixture),'--emit',str(inputs)],stdout=out,stderr=err,timeout=90)
        assert made.returncode==0,root
        for flat in (False,True):assert decode((inputs/('flat.pb' if flat else 'strict.pb')).read_bytes(),flat)==BASE
        for flat,storage,workers in itertools.product((False,True),('chain','cdra'),(1,4)):
            folder=root/f'{int(flat)}-{storage}-{workers}';folder.mkdir();good(r,folder,inputs,flat,storage,workers)
        negatives(r,root,inputs);assert r.children==19
    except BaseException:print(f'descent358_cli_failure_artifacts={root}',file=sys.stderr,flush=True);raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status='PASS',children=r.children,fixture_children=1,original_sites=51,leaf_masks=1632,strict_classes=8,flat_classes=7,backends=2,workers=2,forced_timing=False)))
if __name__=='__main__':main()
