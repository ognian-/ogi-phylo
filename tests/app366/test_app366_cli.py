#!/usr/bin/env python3
"""Independent App366 eight-role authored command and exact retained-bank oracle.

Root executes this file. Closed CLI helpers supply protobuf transport, exact
tuple SPR and four-state Sankoff scoring; the new without-replacement selection,
whole-anchor multistart, top2 retention and command expectations are below.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MAX=(1<<64)-1
PRIMARY=frozenset((24,25))

def literal():
    groups=[(3*i,(3*i+1,3*i+2)) for i in range(8)]
    all_groups=groups[0]
    for group in groups[1:]:all_groups=(all_groups,group)
    return all_groups,(((24,25),(26,27)),((28,29),(30,31)))

def members(tree):return frozenset(n for _,n in h.nodes(tree) if isinstance(n,int))
def universe(tree):
    rows=[]
    def visit(node,path=()):
        if isinstance(node,int):return 1
        a,b=visit(node[0],path+(0,)),visit(node[1],path+(1,))
        if path and a+b==3:rows.append((path,node))
        return a+b
    assert visit(tree)==32
    assert len(rows)==8 and all(len(members(n))==3 for _,n in rows)
    return rows

def local(source,path,seed,starts=10):
    original=h.at(source,path);rng=h.Random(seed);seen={};donors=[];records=[]
    best=source;optimum=h.score(source,False)
    for start in range(starts):
        tree=original;initial=rng.state;before=rng.draws
        if start:
            legal=h.pairs(tree);tree=legal[rng.ordinal(len(legal))][2]
            assert tree!=original
        initial_tree=tree;duplicate=initial_tree in seen;moves=steps=sweeps=0
        if duplicate:tree=seen[initial_tree]
        else:
            for _ in range(3):
                current=h.score(h.replace(source,path,tree),False);minimum=current;next_tree=tree
                legal=h.pairs(tree);moves+=len(legal);sweeps+=1
                for _,_,candidate,_ in legal:
                    whole=h.replace(source,path,candidate)
                    assert PRIMARY in {members(n) for _,n in h.nodes(whole)}
                    value=h.score(whole,False)
                    if value[0]<minimum[0]:minimum=value;next_tree=candidate
                if next_tree==tree:break
                tree=next_tree;steps+=1
            else:raise AssertionError('independent three-leaf descent exceeds3 sweeps')
            seen[initial_tree]=tree
        whole=h.replace(source,path,tree);value=h.score(whole,False)
        endpoint_duplicate=whole==source or whole in donors
        if not endpoint_duplicate:donors.append(whole)
        records.append(dict(initial_rng_state=initial,next_rng_state=rng.state,rng_draws=rng.draws-before,
                            perturbations=int(start>0),start_duplicate=int(duplicate),
                            endpoint_duplicate=int(endpoint_duplicate),moves=moves,steps=steps,sweeps=sweeps))
        if value[0]<optimum[0]:best=whole;optimum=value
    selected=sorted(enumerate(donors),key=lambda item:(h.score(item[1],False)[0],item[0]))[:2]
    return dict(best=best,score=optimum,donors=donors,selected=[d for _,d in selected],rng=rng.state,
                starts=records,moves=sum(r['moves'] for r in records),adopted=best!=source)

def trajectory(seed=19):
    source=literal();used=set();roster=[];records=[]
    for _ in range(8):
        rows=universe(source);available=[i for i,(_,node) in enumerate(rows) if members(node) not in used]
        rng=h.Random(seed);ordinal=available[rng.ordinal(len(available))];path,node=rows[ordinal]
        assert members(node) not in used
        result=local(source,path,rng.state)
        records.append(dict(ordinal=ordinal,remaining=len(available),excluded=8-len(available),
                            members=members(node),local=result,selection_rng=rng.state))
        for donor in result['selected']:
            if donor!=source and donor not in roster:roster.append(donor)
        if result['adopted']:roster.append(source)
        used.add(members(node));source=result['best'];seed=result['rng']
    assert len(used)==8
    return dict(best=source,score=h.score(source,False),rng=seed,roster=roster,records=records)

def setup(inputs):
    t=literal();primary=next(i for i,(_,node) in enumerate(h.nodes(t)) if members(node)==PRIMARY)
    return (h.load(inputs/'triples.pb','carrier')+
            'rs_part_bank_begin(bank,carrier,clade("descent358-leaf-024",2),partitioned);'+
            f'rs_conditional_chart_builder_begin(builder,bank,2,9,"M:{primary}");')

class Runner:
    def __init__(self,args,root):self.args=args;self.root=root;self.count=0
    def run(self,label,program,expected=0):
        self.count+=1;directory=self.root/f'{self.count:02d}-{label}';directory.mkdir()
        (directory/'input.larch').write_text(program)
        argv=[str(self.args.larch3),*h.LIMITS,'--storage','chain','--workers','1']
        (directory/'argv.json').write_text(json.dumps(argv)+'\n')
        with (directory/'stdout').open('w') as out,(directory/'stderr').open('w') as err:
            done=subprocess.run(argv,input=program,text=True,stdout=out,stderr=err,timeout=360)
        text=(directory/'stdout').read_text();error=(directory/'stderr').read_text()
        assert done.returncode==expected,(label,done.returncode,text,error)
        if not expected:assert not error,(label,error)
        return text,error

def good(r,root,inputs):
    truth=trajectory();out=root/'out.pb';bank=root/'out.bank';old=root/'old.pb'
    assert any(len(row['local']['donors'])>2 for row in truth['records'])
    assert any(len(row['local']['selected'])==2 and
               h.score(row['local']['selected'][0],False)[0]==h.score(row['local']['selected'][1],False)[0]
               for row in truth['records'])
    program=setup(inputs)+'rs_part_bank_carrier(old,bank);'
    program+='const lo=1+2;const hi=lo;const loci=2*4;const starts=5+5;const work=1000000000;'
    program+='rs_locus_trajectory_whole(out,builder,18+1,lo,hi,loci,starts,work);'
    program+=f'rs_checkpoint(out,{h.quote(out)});rs_part_bank_checkpoint(bank,{h.quote(bank)});rs_checkpoint(old,{h.quote(old)});'
    program+='rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);rs_score(out);rs_drop(out);rs_drop(old);objects;'
    text,_=r.run('eight-by-ten-explicit-six-numerics',program)
    line=h.one('\n'.join(x for x in text.splitlines() if x.startswith('rs_locus_trajectory_whole out ')),'rs_locus_trajectory_whole')
    h.values(line,scope='mandatory_protected_whole_loci',status='retained_incomplete',stop='locus_limit',
             whole_min_leaves=3,whole_max_leaves=3,retain_per_locus=2,temporary_max_donors=16,
             starts=10,max_sweeps=3,perturbations=1,max_keys=128,published=1,domains_committed=1,
             requested_prefix_completed=1,loci_committed=8,loci_completed=8,loci_published=8,
             total=truth['score'][0],ua=truth['score'][1],next_rng_state=truth['rng'])
    assert int(line['work'])==sum(int(line[key]) for key in ('seed_work','index_work','selector_work','locus_work','final_work','publication_work'))
    assert 0<int(line['final_work']) and int(line['work'])<=int(line['max_work'])<=1000000000
    lines=h.rows('\n'.join(x for x in text.splitlines() if x.startswith('rs_locus_trajectory_whole_locus out ')),'rs_locus_trajectory_whole_locus')
    assert len(lines)==8
    for row,want in zip(lines,truth['records']):
        local_result=want['local']
        h.values(row,canonical_ordinal=want['ordinal'],remaining_loci=want['remaining'],excluded_used_loci=want['excluded'],
                 whole_locus=1,eligible_loci=8,admitted_slots=0,metadata_excluded_slots=0,committed=1,completed=1,
                 starts_attempted=10,starts_finished=10,start_duplicates=sum(s['start_duplicate'] for s in local_result['starts']),
                 endpoint_duplicates=sum(s['endpoint_duplicate'] for s in local_result['starts']),
                 strict_steps=sum(s['steps'] for s in local_result['starts']),local_endpoints=len(local_result['donors']),
                 retained_endpoints=len(local_result['selected']),discarded_endpoints=len(local_result['donors'])-len(local_result['selected']),
                 adopted=int(local_result['adopted']),total=local_result['score'][0],ua=local_result['score'][1],next_rng_state=local_result['rng'])
        assert row['slot'] in ('unavailable','none',str(MAX)),row
    assert h.decode(out.read_bytes(),False)==truth['best'] and h.decode(old.read_bytes(),False)==literal()
    saved=wire.decode(bank.read_bytes());assert len(saved['frames'])==len(truth['roster'])+1
    for frame,wanted in zip(saved['frames'],[truth['best'],*truth['roster']]):assert h.decode(frame[3],False)==wanted
    h.values(h.one(text,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    # Fresh process and owned checkpoint after source/builder/BANK retirement.
    again,_=r.run('fresh-owned-output',h.load(out,'fresh')+'rs_score(fresh);rs_drop(fresh);objects;')
    h.values(h.one(again,'rs_score'),total=truth['score'][0],ua=truth['score'][1])

def negatives(r,inputs):
    bad=(('MIN','0,3,8,10,1000000000'),('MAX','3,2,8,10,1000000000'),
         ('LOCI','3,3,17,10,1000000000'),('STARTS','3,3,8,0,1000000000'),
         ('WORK','3,3,8,10,0'))
    for role,args in bad:
        text,error=r.run('range-'+role,'help;'+setup(inputs)+f'rs_locus_trajectory_whole(out,builder,19,{args});',1)
        assert not text and role in error and 'committed_commands=0;' in error,(role,text,error)
    for i,form in enumerate(('rs_locus_trajectory_whole(out,builder,19,3,3,8,10);',
                             'rs_locus_trajectory_whole(out,builder,19,3,3,8,10,1000000000,7);',
                             'rs_locus_trajectory_whole(out,builder,18446744073709551615+1,3,3,8,10,1000000000);',
                             'rs_locus_trajectory_whole(out,builder,19,missing,3,8,10,1000000000);')):
        text,error=r.run('arity-expression-'+str(i),'help;'+setup(inputs)+form,1)
        assert not text and 'committed_commands=0;' in error,(text,error)
    # First source-order numeric diagnostic wins; all six roles are expressions.
    text,error=r.run('source-order','help;'+setup(inputs)+'rs_locus_trajectory_whole(out,builder,19,2,1,0,0,0);',1)
    assert not text and 'MIN' in error and 'committed_commands=0;' in error
    text,error=r.run('missing-builder',setup(inputs)+'rs_locus_trajectory_whole(out,absent,19,3,3,8,10,1000000000);',1)
    assert not h.rows(text,'rs_locus_trajectory_whole') and error
    # The existing five-role child command remains a different grammar surface.
    text,error=r.run('legacy-extra-roles','help;'+setup(inputs)+'rs_locus_trajectory(out,builder,19,3,3,8,10,1000000000);',1)
    assert not text and 'committed_commands=0;' in error

def main():
    p=argparse.ArgumentParser();p.add_argument('--larch3',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True);p.add_argument('--helpers',type=Path,required=True);args=p.parse_args()
    sys.path.insert(0,str(args.helpers));global h,wire
    import test_larch3_rs_locus_search_cli as h
    import rs_part_bank_v2_oracle as wire
    from rs_scaffold_oracle import _fields
    h.FIELDS=_fields
    root=Path(tempfile.mkdtemp(prefix='ogi-app366-cli-'));r=Runner(args,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:
            done=subprocess.run([str(args.fixture),'--emit',str(inputs)],stdout=out,stderr=err,timeout=120)
        assert done.returncode==0 and h.decode((inputs/'triples.pb').read_bytes(),False)==literal()
        good(r,root,inputs);negatives(r,inputs)
    except BaseException:print('app366_cli_failure_artifacts='+str(root),file=sys.stderr,flush=True);raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status='PASS',children=r.count,fixture_children=1,whole_loci=8,starts_per_locus=10,
                         expected_bank='verified-TOTAL-stable-first-order-top2',history='request-local-exact-members')))
if __name__=='__main__':main()
