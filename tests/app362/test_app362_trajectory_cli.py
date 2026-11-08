#!/usr/bin/env python3
"""C330 source-blind trajectory grammar, exact roster and boundary replay original.

Completed C327 helpers supply only transport, independent tuple SPR geometry,
four-state whole scoring and splitmix rejection sampling. New selection and
multi-locus expectations below are authored independently. Root executes.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MAX=(1<<64)-1
AA=frozenset(range(9));A=frozenset(range(6));BA=frozenset(range(9,16));B=frozenset(range(10,14));PRIMARY=frozenset((22,23))
MARKS=(AA,A,BA,PRIMARY)

def literal():
    a=((((0,1),(2,3)),(4,5)),(6,(7,8)))
    b=(((10,11),(12,13)),(9,(14,15)))
    rest=[(16+2*i,17+2*i) for i in range(8)]
    outside=rest[0]
    for pair in rest[1:]:outside=(outside,pair)
    return ((a,b),outside)

def members(t):return frozenset(n for _,n in h.nodes(t) if isinstance(n,int))
def locate(t,s):
    found=[p for p,n in h.nodes(t) if members(n)==s];assert len(found)==1
    return found[0]
def plan(t):
    positions={members(n):i for i,(_,n) in enumerate(h.nodes(t))}
    return ','.join('M:'+str(positions[s]) for s in (AA,A,BA))
def universe(t):
    rows=[]
    def visit(n,path=()):
        if isinstance(n,int):return 1
        a,b=visit(n[0],path+(0,)),visit(n[1],path+(1,))
        if path and 6<=a+b<=9 and a>=3 and b>=3:rows.append((path,n,(a,b)))
        return a+b
    assert visit(t)==32
    return rows
def choose(t,seed):
    rows=universe(t);assert rows
    rng=h.Random(seed);ordinal=rng.ordinal(len(rows));slot=rng.ordinal(2)
    path,node,counts=rows[ordinal]
    return dict(ordinal=ordinal,slot=slot,path=path+(slot,),anchor=path,counts=counts,seed=rng.state,draws=rng.draws,universe=rows)

def local(source,flat,choice,starts):
    path=choice['path'];original=h.at(source,path);best=source;value=h.score(source,flat);donors=[];rng=h.Random(choice['seed']);seen={};moves=0
    def legal(tree):
        out=[]
        for row in h.pairs(tree):
            whole=h.replace(source,path,row[2]);clades={members(n) for _,n in h.nodes(whole)}
            if all(s in clades for s in MARKS):out.append(row)
        return out
    for start in range(starts):
        tree=original
        if start:
            domain=legal(tree)
            if domain:tree=domain[rng.ordinal(len(domain))][2]
        if tree in seen:tree=seen[tree]
        else:
            key=tree
            for _ in range(3):
                current=h.score(h.replace(source,path,tree),flat);next_tree=tree;minimum=current
                domain=legal(tree);moves+=len(domain)
                for _,_,candidate,_ in domain:
                    score=h.score(h.replace(source,path,candidate),flat)
                    if score[0]<minimum[0]:minimum=score;next_tree=candidate
                if tree==next_tree:break
                tree=next_tree
            else:raise AssertionError('independent local fixture needs more than3 sweeps')
            seen[key]=tree
        whole=h.replace(source,path,tree)
        if whole!=source and whole not in donors:donors.append(whole)
        score=h.score(whole,flat)
        if score[0]<value[0]:best=whole;value=score
    return dict(best=best,score=value,donors=donors,rng=rng.state,moves=moves,adopted=best!=source)
def trajectory(source,flat,seed,starts=1,loci=2,roster=None):
    roster=list(roster if roster is not None else [outside()]);records=[]
    for _ in range(loci):
        selection=choose(source,seed);result=local(source,flat,selection,starts);before=source
        for donor in result['donors']:
            if donor not in [source,*roster]:roster.append(donor)
        if result['adopted']:roster.append(source)
        source=result['best'];records.append((before,selection,result));seed=result['rng']
    return dict(best=source,roster=roster,records=records,rng=seed,score=h.score(source,flat))
def outside():
    source=literal();a=next(p for p,n in h.nodes(source) if n==25);b=next(p for p,n in h.nodes(source) if n==26)
    return h.replace(h.replace(source,a,26),b,25)
def setup(inputs,flat=False):
    return (h.load(inputs/f'source-{int(flat)}.pb','carrier')+
      'rs_part_bank_begin(bank,carrier,clade("descent358-leaf-022",2),partitioned);'+
      h.load(inputs/f'outside-{int(flat)}.pb','outside')+
      'rs_part_bank_add_chart(bank,outside,32,32);rs_drop(outside);'+
      f'rs_conditional_chart_builder_begin(builder,bank,6,9,{h.quote(plan(literal()))});')

class Runner:
    def __init__(self,args,root):self.args=args;self.root=root;self.count=0
    def run(self,label,source,storage='chain',workers=1,expected=0):
        self.count+=1;folder=self.root/f'{self.count:02d}-{label}';folder.mkdir();(folder/'input.larch').write_text(source)
        argv=[str(self.args.larch3),*LIMITS,'--storage',storage,'--workers',str(workers)]
        (folder/'argv.json').write_text(json.dumps(argv)+'\n')
        with (folder/'stdout').open('w') as out,(folder/'stderr').open('w') as err:done=subprocess.run(argv,input=source,text=True,stdout=out,stderr=err,timeout=360)
        text=(folder/'stdout').read_text();errors=(folder/'stderr').read_text();assert done.returncode==expected,(label,done.returncode,text,errors)
        if not expected:assert not errors,(label,errors)
        return text,errors
def aggregate(text,name,truth,loci):
    row=h.one('\n'.join(x for x in text.splitlines() if x.startswith('rs_locus_trajectory '+name+' ')),'rs_locus_trajectory')
    h.values(row,status='retained_incomplete',scope='protected_selected_loci',stop='locus_limit',published=1,domains_committed=1,requested_prefix_completed=1,loci_attempted=loci,loci_committed=loci,loci_completed=loci,loci_published=loci,total=truth['score'][0],ua=truth['score'][1],next_rng_state=truth['rng'])
    assert int(row['work'])==sum(int(row[key]) for key in ('seed_work','index_work','selector_work','locus_work','final_work','publication_work'))
    assert 0<int(row['final_work']) and int(row['work'])<=int(row['max_work'])
    rows=h.rows('\n'.join(x for x in text.splitlines() if x.startswith('rs_locus_trajectory_locus '+name+' ')),'rs_locus_trajectory_locus');assert len(rows)==loci
    for actual,(before,choice,local_result) in zip(rows,truth['records']):
        h.values(actual,canonical_ordinal=choice['ordinal'],slot=choice['slot'],raw_eligible_loci=2,eligible_loci=2,metadata_excluded_loci=0,admitted_slots=4,metadata_excluded_slots=0,committed=1,completed=1,adopted=int(local_result['adopted']),next_rng_state=local_result['rng'],total=local_result['score'][0],ua=local_result['score'][1])
    return row
def bank(path,truth,flat):
    saved=wire.decode(path.read_bytes());assert len(saved['frames'])==len(truth['roster'])+1
    for frame,expected in zip(saved['frames'],[truth['best'],*truth['roster']]):assert h.decode(frame[3],flat)==expected
    assert saved['header'][-2:]==truth['score'];return saved
def good(r,root,inputs,flat,storage,workers):
    folder=root/f'case-{int(flat)}-{storage}-{workers}';folder.mkdir();truth=trajectory(literal(),flat,2);first=trajectory(literal(),flat,2,loci=1);second=trajectory(first['best'],flat,first['rng'],loci=1,roster=first['roster'])
    assert truth['best']==second['best'] and truth['roster']==second['roster'] and truth['rng']==second['rng']
    if not flat:
        assert truth['records'][0][2]['adopted'] and truth['records'][1][1]['ordinal']==1
        first_part=h.at(first['best'],locate(first['best'],A));assert tuple(len(members(child)) for child in first_part)==(5,1)
        assert len(universe(first['best']))==2
    final=folder/'direct.pb';direct=folder/'direct.bank';mid=folder/'mid.bank';cb=folder/'mid.cb2';replayed=folder/'replayed.bank';replayed_pb=folder/'replayed.pb';old=folder/'old.pb'
    program=setup(inputs,flat)+'rs_part_bank_carrier(old_alias,bank);const loci=1+1;const starts=2-1;rs_locus_trajectory(final,builder,2,loci,starts);rs_part_bank_carrier(current,bank);'
    program+=f'rs_checkpoint(final,{h.quote(final)});rs_checkpoint(old_alias,{h.quote(old)});rs_part_bank_checkpoint(bank,{h.quote(direct)});'
    program+='rs_drop(carrier);rs_drop(final);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);rs_score(current);rs_drop(current);rs_drop(old_alias);objects;'
    text,_=r.run('two-loci',program,storage,workers);direct_row=aggregate(text,'final',truth,2);assert h.decode(final.read_bytes(),flat)==truth['best'] and h.decode(old.read_bytes(),flat)==literal();bank(direct,truth,flat)
    h.values(h.one(text,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    program=setup(inputs,flat)+f'rs_locus_trajectory(first,builder,2,1,1);rs_part_bank_checkpoint(bank,{h.quote(mid)});rs_conditional_chart_builder_checkpoint(builder,{h.quote(cb)});rs_drop(first);rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;'
    text,_=r.run('first-boundary',program,storage,workers);first_row=aggregate(text,'first',first,1);bank(mid,first,flat)
    program=f'rs_part_bank_restore(bank,{h.quote(mid)});rs_part_bank_carrier(restored,bank);rs_conditional_chart_builder_restore(builder,bank,6,9,{h.quote(plan(first["best"]))},{h.quote(cb)});'
    program+=f'rs_locus_trajectory(second,builder,{first["rng"]},1,1);rs_part_bank_carrier(actual,bank);rs_checkpoint(second,{h.quote(replayed_pb)});rs_part_bank_checkpoint(bank,{h.quote(replayed)});'
    program+='rs_drop(restored);rs_drop(second);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);rs_score(actual);rs_drop(actual);objects;'
    text,_=r.run('fresh-restored-second',program,storage,workers);second_row=aggregate(text,'second',second,1);bank(replayed,second,flat)
    assert direct.read_bytes()==replayed.read_bytes() and final.read_bytes()==replayed_pb.read_bytes()
    h.values(h.one(text,'rs_score'),total=truth['score'][0],ua=truth['score'][1]);h.values(h.one(text,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    print(json.dumps(dict(case=str(folder),direct_work=int(direct_row['work']),two_invocation_work=int(first_row['work'])+int(second_row['work']),restore_work_extra=True,exact_final_bytes=True,exact_roster=True,exact_rng=True)))
def negatives(r,inputs):
    forms=('rs_locus_trajectory(out,builder,2,0,1);','rs_locus_trajectory(out,builder,2,17,1);','rs_locus_trajectory(out,builder,2,1,0);','rs_locus_trajectory(out,builder,2,1,17);','rs_locus_trajectory(out,builder,2,1,1,1000);','rs_locus_trajectory(out,builder,18446744073709551615+1,1,1);','rs_locus_trajectory(out,builder,2,1);','rs_part_bank_carrier(alias,bank,carrier);')
    for i,bad in enumerate(forms):
        text,error=r.run(f'refine-denial-{i}','help;'+setup(inputs)+bad,expected=1);assert not text and 'committed_commands=0;' in error
    text,error=r.run('missing-builder',setup(inputs)+'rs_locus_trajectory(out,absent,2,1,1);',expected=1);assert not h.rows(text,'rs_locus_trajectory')

def main():
    p=argparse.ArgumentParser();p.add_argument('--larch3',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True);p.add_argument('--helpers',type=Path,required=True);args=p.parse_args();sys.path.insert(0,str(args.helpers));global h,wire,LIMITS
    import test_larch3_rs_locus_search_cli as h
    import rs_part_bank_v2_oracle as wire
    from rs_scaffold_oracle import _fields
    h.FIELDS=_fields;LIMITS=list(h.LIMITS)
    root=Path(tempfile.mkdtemp(prefix='ogi-app362-cli-'));r=Runner(args,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:done=subprocess.run([str(args.fixture),'--emit',str(inputs)],stdout=out,stderr=err,timeout=120)
        assert done.returncode==0
        for flat in (False,True):assert h.decode((inputs/f'source-{int(flat)}.pb').read_bytes(),flat)==literal()
        good(r,root,inputs,False,'chain',1);good(r,root,inputs,True,'cdra',4);negatives(r,inputs)
    except BaseException:print(f'app362_cli_failure_artifacts={root}',file=sys.stderr,flush=True);raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status='PASS',children=r.count,fixture_children=1,original_sites=51,exact_boundary_replay=True)))
if __name__=='__main__':main()
