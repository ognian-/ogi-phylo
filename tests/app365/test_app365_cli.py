#!/usr/bin/env python3
"""Source-blind App365 authored continuation/restore original. Root executes.

The C++ fixture emits inert raw PB inputs only. This module independently
reconstructs tuple SPR geometry, full observation masks, Sankoff TOTAL/UA,
SplitMix64 history, key order and start/donor expectations; no producer report
supplies a scientific expectation and no current test helper is imported.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MIB=1<<20
NONE=(1<<64)-1
WEIGHTS=(3,3,5,7,2,1,5,17)
REFS=(0,1,3,0,0,0,0,3)
IDENTITY=b'App365-original-eight-leaf-domain-v1'
NAMES=tuple(f'App365-leaf-{i:02d}' for i in range(8))
LOCAL=((0,1),(2,3))
SOURCE=((LOCAL,4),(5,(6,7)))
BASIS=((LOCAL,4),(6,(5,7)))
BUILDER_DONOR=((((0,2),(1,3)),4),(5,(6,7)))
LIMITS=('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(4*1024*MIB),
        '--controller-bytes',str(64*MIB),'--score-bytes',str(64*MIB),
        '--output-bytes',str(64*MIB),'--merge-bytes',str(64*MIB),
        '--seed-bytes',str(64*MIB),'--working-bytes',str(64*MIB),
        '--max-node-site-work','1000000000','--tile-sites','3')

def mask(leaf,p):
    if p==0:return 2 if leaf%2 else 1
    if p==1:return 1 if leaf%2 else 2
    if p==2:return (3,1,12,2,3,5,10,15)[leaf]
    if p==3:return 1
    if p==4:return 1 if leaf<4 else 2
    if p==5:return 1 if leaf<4 else (1 if leaf%2 else 4)
    if p==6:return 2 if leaf<4 else 8
    assert p==7
    return 8

def sites():
    return tuple(p for p,w in enumerate(WEIGHTS) for _ in range(w))
REFERENCE=bytes(b'ACGT'[REFS[p]] for p in sites())
MASKS={name:tuple(mask(leaf,p) for p in sites()) for leaf,name in enumerate(NAMES)}

def nodes(t,path=()):
    yield path,t
    if not isinstance(t,int):
        yield from nodes(t[0],path+(0,))
        yield from nodes(t[1],path+(1,))

def at(t,path):
    for side in path:t=t[side]
    return t

def replace(t,path,value):
    if not path:return value
    children=list(t)
    children[path[0]]=replace(children[path[0]],path[1:],value)
    return tuple(children)

def costs(t,p):
    if isinstance(t,int):return tuple(0 if mask(t,p)&(1<<s) else 10**6 for s in range(4))
    a,b=costs(t[0],p),costs(t[1],p)
    return tuple(min(a[z]+(z!=s) for z in range(4))+min(b[z]+(z!=s) for z in range(4)) for s in range(4))

def score(t):
    total=ua=0
    for p,(w,ref) in enumerate(zip(WEIGHTS,REFS)):
        c=costs(t,p)
        u=int(c[ref]!=min(c))
        v=min(x+(s!=ref) for s,x in enumerate(c))
        assert v==min(c)+u
        total+=v*w
        ua+=u*w
    return total,ua

def expected_pairs(t):
    # An N-node binary carrier minus a proper k-node cut and its suppressed
    # parent has N-k-1 residual edge targets, less the one identity bridge.
    def leaves(n):return sum(isinstance(value,int) for _,value in nodes(n))
    assert leaves(t)==4
    count=sum(7-(2*leaves(cut)-1)-2 for path,cut in nodes(t) if path)
    assert count==(20 if leaves(t[0])==2 else 18)
    return count

def legal(t):
    ids={p:n for p,n in nodes(t) if isinstance(n,int)}
    next_id=4
    def post(n,p=()):
        nonlocal next_id
        if isinstance(n,int):return
        post(n[0],p+(0,));post(n[1],p+(1,))
        ids[p]=next_id;next_id+=1
    post(t)
    assert next_id==7
    rows=[]
    for cut_path,cut in nodes(t):
        if not cut_path:continue
        parent=cut_path[:-1]
        sibling_path=parent+(1-cut_path[-1],)
        residual=replace(t,parent,at(t,sibling_path))
        for target_path,_ in nodes(t):
            if target_path==parent or target_path==sibling_path or target_path[:len(cut_path)]==cut_path:continue
            new_path=(parent+target_path[len(sibling_path):]
                      if target_path[:len(sibling_path)]==sibling_path else target_path)
            candidate=replace(residual,new_path,(at(residual,new_path),cut))
            rows.append((ids[cut_path],ids[target_path],candidate))
    assert len(rows)==expected_pairs(t)
    return sorted(rows,key=lambda x:x[:2])

def shape_controls():
    counts={18:0,20:0}
    for a in range(4):
        for b in range(4):
            for c in range(4):
                for d in range(4):
                    if len({a,b,c,d})!=4:continue
                    shapes=((((a,b),c),d),((a,(b,c)),d),((a,b),(c,d)),
                            (a,((b,c),d)),(a,(b,(c,d))))
                    for t in shapes:
                        expected=expected_pairs(t)
                        assert len(legal(t))==expected
                        counts[expected]+=1
    assert counts=={18:96,20:24}
    return counts

class Random:
    def __init__(self,state):self.state=state;self.draws=0
    def choose(self,bound):
        assert bound
        if bound==1:return 0
        threshold=((1<<64)-bound)%bound
        while True:
            self.state=(self.state+0x9e3779b97f4a7c15)&NONE
            z=self.state
            z=((z^(z>>30))*0xbf58476d1ce4e5b9)&NONE
            z=((z^(z>>27))*0x94d049bb133111eb)&NONE
            z^=z>>31;self.draws+=1
            if z>=threshold:return z%bound

def predict(starts=6,seed=7):
    rng=Random(seed);keys=[];initials=[];donors=[];records=[];best=SOURCE;value=score(best)
    def remember(t):
        if t not in keys:keys.append(t)
        return keys.index(t)
    for ordinal in range(starts):
        t=LOCAL;initial=rng.state;before=rng.draws
        if ordinal:
            pairs=legal(t);t=pairs[rng.choose(len(pairs))][2]
        index=remember(t);duplicate=next((i for i,old in enumerate(initials) if old==index),NONE)
        initials.append(index);moves=steps=sweeps=0
        if duplicate!=NONE:
            endpoint=records[duplicate]['endpoint'];donor=records[duplicate]['donor'];endpoint_duplicate=True
        else:
            for _ in range(3):
                pairs=legal(t);minimum=score(replace(SOURCE,(0,0),t));next_tree=t
                for _,_,candidate in pairs:
                    v=score(replace(SOURCE,(0,0),candidate))
                    if v[0]<minimum[0]:minimum=v;next_tree=candidate
                sweeps+=1;moves+=len(pairs)
                if next_tree==t:break
                steps+=1;t=next_tree;remember(t)
            else:raise AssertionError('literal CLI oracle exceeds the documented three-sweep default')
            endpoint=t;whole=replace(SOURCE,(0,0),endpoint)
            endpoint_duplicate=whole==SOURCE or whole in donors
            donor=donors.index(whole) if whole in donors else NONE
            if not endpoint_duplicate:donor=len(donors);donors.append(whole)
        whole=replace(SOURCE,(0,0),endpoint);objective=score(whole)
        if objective[0]<value[0]:value=objective;best=whole
        records.append(dict(endpoint=endpoint,donor=donor,duplicate=duplicate,
            endpoint_duplicate=endpoint_duplicate,moves=moves,steps=steps,sweeps=sweeps,
            initial=initial,next=rng.state,draws=rng.draws-before,score=objective))
    return dict(best=best,score=value,keys=keys,donors=donors,records=records,rng=rng.state,
                draws=rng.draws,moves=sum(r['moves'] for r in records),steps=sum(r['steps'] for r in records),
                start_duplicates=sum(r['duplicate']!=NONE for r in records),
                endpoint_duplicates=sum(r['endpoint_duplicate'] for r in records))

# Minimal ordinary protobuf transport. Deliberately separate from the tuple and
# scientific oracle; the decoded terminal observation domain is checked whole.
def fields(data):
    offset=0
    def varint():
        nonlocal offset
        value=shift=0
        while True:
            assert offset<len(data) and shift<70
            byte=data[offset];offset+=1;value|=(byte&127)<<shift
            if byte<128:return value
            shift+=7
    while offset<len(data):
        tag=varint();number,wire=tag>>3,tag&7
        assert number
        if wire==0:value=varint()
        elif wire==2:
            size=varint();assert offset+size<=len(data)
            value=data[offset:offset+size];offset+=size
        elif wire in (1,5):
            size=8 if wire==1 else 4
            assert offset+size<=len(data)
            value=data[offset:offset+size];offset+=size
        else:raise AssertionError(('unsupported protobuf wire',wire))
        yield number,value

def decode(data):
    names={};edges=[];identity=reference=None
    for number,payload in fields(data):
        if number==3:assert identity is None;identity=payload
        elif number==4:assert reference is None;reference=payload
        elif number==2:
            pairs=list(fields(payload));row=dict(pairs);assert len(row)==len(pairs) and row[1] not in names
            names[row[1]]=row.get(2,b'').decode()
        elif number==1:
            row={};changes=[]
            for key,value in fields(payload):
                if key==5:
                    pairs=list(fields(value));mutation=dict(pairs);assert len(pairs)==len(mutation)
                    alleles=mutation[3]
                    alleles=[alleles] if isinstance(alleles,int) else list(alleles)
                    assert alleles and len(set(alleles))==len(alleles) and all(0<=s<4 for s in alleles)
                    changes.append((mutation[1]-1,sum(1<<s for s in alleles)))
                else:assert key not in row;row[key]=value
            assert len(changes)==len(dict(changes))
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference==REFERENCE and identity==IDENTITY
    children={};incoming=set()
    for parent,child,side,changes in edges:
        assert parent in names and child in names and child not in incoming and parent!=child
        children.setdefault(parent,[]).append((side,child,changes));incoming.add(child)
    roots=set(names)-incoming;assert len(roots)==1
    root,=roots;seen=set();observed={}
    def walk(node,state):
        assert node not in seen;seen.add(node)
        rows=sorted(children.get(node,()))
        if not rows:
            assert names[node] in NAMES and names[node] not in observed
            observed[names[node]]=tuple(state)
            return NAMES.index(names[node])
        assert not names[node] and [side for side,_,_ in rows]==([0] if node==root else [0,1])
        result=[]
        for _,child,changes in rows:
            current=list(state)
            for site,value in changes:
                assert 0<=site<len(REFERENCE) and 0<value<16
                current[site]=value
            result.append(walk(child,current))
        return result[0] if node==root else tuple(result)
    result=walk(root,[1<<b'ACGT'.index(c) for c in REFERENCE])
    assert seen==set(names) and observed==MASKS and len(names)==16 and len(edges)==15
    return result

def quote(s):return json.dumps(str(s))
def load(path,name):return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'
def rows(text,tag):
    found=[]
    for line in text.splitlines():
        if line.startswith(tag+' '):
            entries=[word.split('=',1) for word in line.split() if '=' in word]
            assert len(entries)==len(dict(entries)),line
            found.append(dict(entries))
    return found

def one(text,tag):
    found=rows(text,tag);assert len(found)==1,(tag,found,text)
    return found[0]

def values(row,**expected):
    for key,value in expected.items():assert row[key]==str(value),(key,value,row)

def setup(inputs):
    preorder={node:i for i,(_,node) in enumerate(nodes(SOURCE))}
    plan=','.join(f'M:{preorder[node]}' for node in (SOURCE[0],LOCAL))
    return (load(inputs/'source.pb','carrier')+
      'rs_part_bank_begin(bank,carrier,clade("App365-leaf-06",2),partitioned);'+
      load(inputs/'builder-donor.pb','outside')+
      'rs_part_bank_add_chart(bank,outside,4,5);rs_drop(outside);'+
      f'rs_conditional_chart_builder_begin(builder,bank,4,5,{quote(plan)});')

def begin(name,workers=1,starts=6):
    return f'rs_locus_search_begin({name},carrier,builder,clade("App365-leaf-00",5),0,7,{starts},{workers});'

def state(row,truth,starts,phase):
    values(row,phase=phase,scope='fixed_context_complete_start_boundaries',starts_finished=starts,
           max_starts=6,next_rng_state=truth['rng'],rng_draws=truth['draws'],keys=len(truth['keys']),
           donors=len(truth['donors']),start_duplicates=truth['start_duplicates'],
           endpoint_duplicates=truth['endpoint_duplicates'],moves_scored=truth['moves'],
           strict_steps=truth['steps'],total=truth['score'][0],ua=truth['score'][1],retained=1)
    assert int(row['setup_work'])+int(row['search_work'])<=int(row['max_work'])
    assert int(row['clone_work'])>0 and int(row['setup_work'])>0
    for role in ('observations','context_owner','local_owner','scratch','control','output'):
        assert 0<=int(row[role+'_current_bytes'])<=int(row[role+'_peak_bytes'])<=int(row[role+'_limit_bytes'])
    return row

class Runner:
    def __init__(self,args,root):self.args=args;self.root=root;self.children=0
    def run(self,label,program,storage='chain',workers=1,expected=0):
        self.children+=1
        folder=self.root/f'{self.children:02d}-{label}';folder.mkdir()
        (folder/'input.larch').write_text(program)
        command=[str(self.args.larch3),*LIMITS,'--storage',storage,'--workers',str(workers)]
        (folder/'argv.json').write_text(json.dumps(command,indent=2)+'\n')
        with (folder/'stdout').open('w') as out,(folder/'stderr').open('w') as err:
            done=subprocess.run(command,input=program,text=True,stdout=out,stderr=err,timeout=240)
        text=(folder/'stdout').read_text(errors='replace');error=(folder/'stderr').read_text(errors='replace')
        assert done.returncode==expected,(label,done.returncode,text,error)
        if not expected:assert not error,(label,error)
        return text,error

def good(r,root,inputs,storage,workers):
    directory=root/f'good-{storage}-{workers}';directory.mkdir()
    archive=directory/'held.spr';direct=directory/'direct.pb';restored=directory/'restored.pb'
    program=setup(inputs)+begin('whole',workers)+'rs_locus_search_advance(whole,16);'
    program+='rs_locus_search_finish(direct,whole);'+f'rs_checkpoint(direct,{quote(direct)});'
    program+='rs_locus_search_drop(whole);rs_drop(direct);'+begin('stepped',workers)
    # Retire the original source, builder, bank and their provider holders before
    # the first numerical advance of this independently detached session.
    program+='rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'
    program+='rs_locus_search_advance(stepped,1);rs_locus_search_status(stepped);rs_locus_search_advance(stepped,0);rs_locus_search_status(stepped);rs_locus_search_advance(stepped,1);'
    program+=f'rs_locus_search_checkpoint(stepped,{quote(archive)});rs_locus_search_drop(stepped);objects;'
    text,_=r.run(f'owned-and-save-{storage}-{workers}',program,storage,workers)
    truth=predict();first=predict(1);prefix=predict(2)
    finish=state(one(text,'rs_locus_search_finish'),truth,6,'finished')
    assert decode(direct.read_bytes())==truth['best']
    statuses=rows(text,'rs_locus_search_status');assert len(statuses)==2
    state(statuses[0],first,1,'paused');state(statuses[1],first,1,'paused')
    for key in ('starts_attempted','starts_finished','keys','donors','next_rng_state','rng_draws',
                'setup_work','clone_work','search_work','copy_bytes','advances','max_work'):
        assert statuses[0][key]==statuses[1][key],(key,statuses)
    values(statuses[0],source_current=0,detached=1)
    checkpoint=one(text,'rs_locus_search_checkpoint')
    values(checkpoint,starts_finished=2,next_rng_state=prefix['rng'],donors=len(prefix['donors']),
           total=prefix['score'][0],ua=prefix['score'][1],completed=1,archive_published=1,
           trusted_saved_computation=1)
    assert int(checkpoint['persistence_work'])>0 and int(checkpoint['bytes'])>0
    drops=rows(text,'rs_locus_search_drop');assert len(drops)==2
    for drop in drops:values(drop,role_snapshot_before_retirement=1)
    values(one(text,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    saved_bytes=archive.read_bytes()
    program=load(inputs/'basis-other-topology.pb','basis')
    program+=f'rs_locus_search_restore(resumed,basis,{quote(archive)});rs_drop(basis);'
    program+='rs_locus_search_status(resumed);rs_locus_search_advance(resumed,2);rs_locus_search_advance(resumed,16);'
    program+=f'rs_locus_search_finish(restored,resumed);rs_locus_search_drop(resumed);rs_score(restored);rs_checkpoint(restored,{quote(restored)});rs_drop(restored);objects;'
    text,_=r.run(f'fresh-basis-restore-{storage}-{workers}',program,storage,workers)
    receipt=one(text,'rs_locus_search_restore')
    values(receipt,starts_finished=2,next_rng_state=prefix['rng'],completed=1,restored=1,
           integrity_checked=1,trusted_saved_computation=1)
    assert int(receipt['context_work'])>0 and int(receipt['preparation_work'])>0 and int(receipt['witness_work'])>0
    state(one(text,'rs_locus_search_status'),prefix,2,'paused')
    resumed=state(one(text,'rs_locus_search_finish'),truth,6,'finished')
    for key in ('keys','donors','best_donor','start_duplicates','endpoint_duplicates','moves_scored',
                'strict_steps','initial_rng_state','attempted_rng_state','next_rng_state','rng_draws',
                'total','ua','setup_work','clone_work','search_work','seed_work','start_work','sweep_work',
                'key_work','publication_work','copy_bytes','max_work'):
        assert finish[key]==resumed[key],(key,finish[key],resumed[key])
    assert decode(restored.read_bytes())==truth['best'] and archive.read_bytes()==saved_bytes
    values(one(text,'rs_score'),total=truth['score'][0],ua=truth['score'][1])
    values(one(text,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    return archive

def negatives(r,root,inputs,archive):
    before=archive.read_bytes()
    malformed=(
      'rs_locus_search_begin(s,carrier,builder,clade("App365-leaf-00",5),0,7);',
      'rs_locus_search_advance(s);',
      'rs_locus_search_status(s,1);',
      'rs_locus_search_finish(out);',
      'rs_locus_search_drop(s,1);',
      'rs_locus_search_checkpoint(s);',
      'rs_locus_search_restore(s,basis);',
    )
    for index,bad in enumerate(malformed):
        text,error=r.run(f'grammar-{index}','help;'+setup(inputs)+bad,expected=1)
        assert not text and 'committed_commands=0;' in error
    denied=root/'never-published.spr'
    text,_=r.run('save-before-start',setup(inputs)+begin('empty')+f'rs_locus_search_checkpoint(empty,{quote(denied)});',expected=1)
    assert not denied.exists() and not rows(text,'rs_locus_search_checkpoint')
    text,_=r.run('stale-owner-name',setup(inputs)+begin('old')+'rs_locus_search_drop(old);rs_locus_search_status(old);',expected=1)
    assert not rows(text,'rs_locus_search_status')
    for index,name in enumerate(('wrong-identity.pb','wrong-name.pb','wrong-site-map.pb')):
        text,_=r.run(f'wrong-basis-{index}',load(inputs/name,'basis')+f'rs_locus_search_restore(refused,basis,{quote(archive)});',expected=1)
        assert not rows(text,'rs_locus_search_restore')
    # A refused exclusive publication cannot replace the archive or alter its
    # authoritative completed prefix, even in an independent restored process.
    text,_=r.run('noreplace',load(inputs/'basis-other-topology.pb','basis')+
        f'rs_locus_search_restore(live,basis,{quote(archive)});rs_locus_search_checkpoint(live,{quote(archive)});',expected=1)
    assert not rows(text,'rs_locus_search_checkpoint') and archive.read_bytes()==before
    damaged=root/'truncated.spr';damaged.write_bytes(before[:len(before)//2])
    text,_=r.run('truncated',load(inputs/'source.pb','basis')+f'rs_locus_search_restore(refused,basis,{quote(damaged)});',expected=1)
    assert not rows(text,'rs_locus_search_restore') and archive.read_bytes()==before

def main():
    p=argparse.ArgumentParser();p.add_argument('--larch3',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True)
    args=p.parse_args();shape_counts=shape_controls();root=Path(tempfile.mkdtemp(prefix='ogi-App365-cli-'));r=Runner(args,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:
            result=subprocess.run([str(args.fixture),'--emit',str(inputs)],stdout=out,stderr=err,timeout=120)
        assert result.returncode==0
        assert decode((inputs/'source.pb').read_bytes())==SOURCE
        assert decode((inputs/'basis-other-topology.pb').read_bytes())==BASIS
        assert decode((inputs/'builder-donor.pb').read_bytes())==BUILDER_DONOR
        archive=good(r,root,inputs,'chain',1)
        good(r,root,inputs,'cdra',4)
        negatives(r,root,inputs,archive)
        assert r.children==18
    except BaseException:
        print(f'App365_cli_failure_artifacts={root}',file=sys.stderr,flush=True)
        raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status='PASS',cli_children=r.children,fixture_children=1,weighted_classes=8,
        original_sites=sum(WEIGHTS),fresh_process_restore=True,independent_masks_and_TOTAL_UA=True,
        exact_ordered_payloads=True,exact_history_and_held_cap=True,comb18_controls=shape_counts[18],
        balanced20_controls=shape_counts[20],forced_gain=False,forced_timing=False)))
if __name__=='__main__':main()
