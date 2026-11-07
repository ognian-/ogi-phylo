#!/usr/bin/env python3
"""Independent App360 tuples/whole states/roster/persistence originals.

Only held C326 transport, geometry and whole-value helpers are imported. The
new current-carrier round and its two-locus model are authored independently.
Root alone executes; raw child streams are opened before child invocation.
"""
import argparse
import itertools
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MAX=(1<<64)-1
A=set(range(6));AA=set(range(7));B=set(range(10,14));BA=set(range(7,14));PRIMARY={22,23}
LIMITS=('--memory-bytes',str(128<<20),'--aggregate-bytes',str(1024<<20),
 '--controller-bytes',str(16<<20),'--seed-bytes',str(16<<20),'--working-bytes',str(16<<20),
 '--score-bytes',str(16<<20),'--merge-bytes',str(16<<20),'--output-bytes',str(16<<20),
 '--max-node-site-work','1000000000','--tile-sites','3')

def members(t):return {n for _,n in h.nodes(t) if isinstance(n,int)}
def locate(t,wanted):
    found=[p for p,n in h.nodes(t) if members(n)==wanted]
    assert len(found)==1 and found[0];return found[0]
def preorder(t,wanted):
    found=[i for i,(_,n) in enumerate(h.nodes(t)) if members(n)==wanted]
    assert len(found)==1;return found[0]
def plan(t,optional=frozenset((0,1))):
    groups=[('M',AA),('M',A)]+([('O',optional)] if optional else [])+[('M',BA)]
    return ','.join(f'{kind}:{preorder(t,group)}' for kind,group in groups)
def outside():
    t=h.BASE;p=next(p for p,n in h.nodes(t) if n==25);q=next(p for p,n in h.nodes(t) if n==26)
    return h.replace(h.replace(t,p,26),q,25)
class Oracle:
    """Finite full-tree four-state optimization; local IDs from tuple paths."""
    def __init__(self,source,flat,part,seed,starts):
        self.source=source;self.flat=flat;self.seed=h.score(source,flat);self.best=source;self.optimum=self.seed;self.best_donor=MAX
        self.donors=[];self.rows=[];self.records=[];self.keys=set();rng=h.Random(seed);seen={}
        self.sweeps=self.steps=self.moves=self.plateaus=self.start_duplicates=self.endpoint_duplicates=0
        path=locate(source,part);original=h.at(source,path)
        protected=(AA,A,frozenset((0,1)),BA,PRIMARY)
        def domain(local):
            # Materialize EVERY raw legal candidate and rebuild the COMPLETE
            # logical clade roster. No ancestor predicate determines truth.
            raw=h.pairs(local);eligible=[]
            for pair in raw:
                whole=h.replace(source,path,pair[2]);sets={frozenset(members(n)) for _,n in h.nodes(whole)}
                if all(frozenset(mark) in sets for mark in protected):eligible.append(pair)
            return eligible
        self.initial_raw=len(h.pairs(original));self.initial_eligible=len(domain(original))
        self.relevant=sum(mark<part and len(mark)>1 for mark in protected)

        for start in range(starts):
            local=original;initial=rng.state;draws=rng.draws
            if start:
                legal=domain(local);local=legal[rng.ordinal(len(legal))][2]
            self.keys.add(local);duplicate=seen.get(local,MAX)
            row=dict(ordinal=start,duplicate_of=duplicate,initial_rng_state=initial,attempted_rng_state=rng.state,
                next_rng_state=rng.state,rng_draws=rng.draws-draws,perturbations=int(start>0),sweeps=0,moves_scored=0,
                strict_steps=0,donor=MAX,attempted=1,start_duplicate=int(duplicate!=MAX),endpoint_duplicate=0,
                verified=1,completed=1,plateau=1,no_eligible=0,stop='none')
            if duplicate!=MAX:
                local=h.at(self.rows[duplicate],path);row['endpoint_duplicate']=1;self.start_duplicates+=1
            else:
                seen[local]=start
                for _ in range(3):
                    current=h.score(h.replace(source,path,local),flat);best=current;chosen=local;legal=domain(local)
                    row['sweeps']+=1;row['moves_scored']+=len(legal)
                    for _,_,candidate,_ in legal:
                        value=h.score(h.replace(source,path,candidate),flat)
                        if value[0]<best[0]:best=value;chosen=candidate
                    if chosen==local:self.plateaus+=1;break
                    local=chosen;self.keys.add(local);row['strict_steps']+=1
                else:raise AssertionError('independent literal exceeds the authored three sweeps')
            whole=h.replace(source,path,local);self.rows.append(whole)
            if local==original:row['endpoint_duplicate']=1
            elif whole in self.donors:row['endpoint_duplicate']=1;row['donor']=self.donors.index(whole)
            else:row['donor']=len(self.donors);self.donors.append(whole)
            self.endpoint_duplicates+=row['endpoint_duplicate'];self.sweeps+=row['sweeps'];self.moves+=row['moves_scored'];self.steps+=row['strict_steps']
            value=h.score(whole,flat);row.update(contextual_total=value[0],total=value[0],ua=value[1]);self.records.append(row)
            if value[0]<self.optimum[0]:self.best=whole;self.optimum=value;self.best_donor=row['donor']
        self.rng=rng.state;self.draws=rng.draws;self.adopted=self.optimum[0]<self.seed[0]

def read_pb(path,flat):return h.decode(path.read_bytes(),flat)
def setup(inputs,flat=False,optimal=False,optional=frozenset((0,1))):
    carrier=h.BASE;kind=1 if flat else 0
    donor=inputs/('unprotected-best.pb' if optimal else f'outside-{kind}.pb')
    return (h.load(inputs/f'source-{kind}.pb','carrier')+
      'rs_part_bank_begin(bank,carrier,clade("descent358-leaf-022",2),partitioned);'+
      h.load(donor,'donor')+'rs_part_bank_add_chart(bank,donor,32,32);rs_drop(donor);'+
      f'rs_conditional_chart_builder_begin(builder,bank,{2 if optional else 6},7,{h.quote(plan(carrier,optional))});')
def command(dest,source,second,seed,starts):
    return f'rs_locus_round_protected({dest},{source},builder,clade("descent358-leaf-{7 if second else 0:03d}",7),{int(second)},{seed},{starts});'

class Runner:
    def __init__(self,args,root):self.args=args;self.root=root;self.children=0
    def invoke(self,label,program,storage='chain',workers=1,expected=0):
        self.children+=1;folder=self.root/f'child-{self.children:02d}-{label}';folder.mkdir();(folder/'input.larch').write_text(program)
        argv=[str(self.args.larch3),*LIMITS,'--workers',str(workers),'--storage',storage];(folder/'argv.json').write_text(json.dumps(argv)+'\n')
        with (folder/'stdout').open('w') as out,(folder/'stderr').open('w') as err:
            result=subprocess.run(argv,input=program,text=True,stdout=out,stderr=err,timeout=300)
        result.stdout=(folder/'stdout').read_text(errors='replace');result.stderr=(folder/'stderr').read_text(errors='replace')
        assert result.returncode==expected,(label,result.returncode,result.stdout,result.stderr)
        if not expected:assert not result.stderr,(label,result.stderr)
        print(f'protected360_cli_child={self.children} label={label} exit={result.returncode}',flush=True);return result

def round_row(output,dest,truth,seed,starts,slot,before_version,roster,builder_version):
    # Row parsing has no destination field; select by literal command prefix.
    text='\n'.join(line for line in output.splitlines() if line.startswith('rs_locus_round_protected '+dest+' '))
    row=h.one(text,'rs_locus_round_protected')
    added=[];known=[truth.source,*roster]
    for donor in truth.donors:
        if donor not in known:added.append(donor);known.append(donor)
    whole_duplicates=len(truth.donors)-len(added)
    resulting=[*roster,*added]+([truth.source] if truth.adopted else [])
    delta=len(added)+int(truth.adopted)
    h.values(row,status='complete',scope='fixed_context_protected_local_multistart_round',stop='none',stop_error='none',slot=slot,
        part_leaves=4 if slot else 6,local_nodes=7 if slot else 11,classes=7 if truth.flat else 8,sites=51,
        moves=len(h.pairs(h.at(truth.source,locate(truth.source,B if slot else A)))),
        starts=starts,max_sweeps=3,perturbations=1,max_keys=128,max_donors=8,
        baseline_total=truth.seed[0],baseline_ua=truth.seed[1],identity_total=truth.seed[0],total=truth.optimum[0],ua=truth.optimum[1],
        prepared=1,seed_verified=1,retained=1,retained_is_seed=int(not truth.adopted),completed=1,improved=int(truth.adopted),
        initial_rng_state=seed,attempted_rng_state=truth.rng,next_rng_state=truth.rng,rng_draws=truth.draws,
        starts_attempted=starts,starts_finished=starts,start_duplicates=truth.start_duplicates,endpoint_duplicates=truth.endpoint_duplicates,
        sweeps_attempted=truth.sweeps,sweeps_completed=truth.sweeps,strict_steps=truth.steps,plateaus=truth.plateaus,moves_scored=truth.moves,
        keys=len(truth.keys),donors=len(truth.donors),best_donor=truth.best_donor,whole_duplicates=whole_duplicates,
        donors_published=len(added),logical_sources_added=delta,bank_before_version=before_version,bank_after_version=before_version+delta,
        bank_before_donors=len(roster),bank_after_donors=len(resulting),builder_before_version=builder_version,builder_after_version=builder_version+delta,
        adopted=int(truth.adopted),context_rebuilt=int(truth.adopted),plan_remapped=int(truth.adopted),old_carrier_retained=int(truth.adopted),
        rebase_prepared=int(truth.adopted),builder_refresh_completed=int(truth.adopted),marked_ports=4 if truth.adopted else 0,
        final_verified=1,final_total=truth.optimum[0],final_ua=truth.optimum[1],published=1,domains_committed=1,cancelled=0)
    h.values(row,protection_enabled=1,protection_bound=1,protection_requested=5,protection_unique=5,protection_relevant=truth.relevant,protection_trivial=5-truth.relevant,
        protection_initial_raw_moves=truth.initial_raw,protection_initial_eligible_moves=truth.initial_eligible)
    assert int(row['protection_work'])==sum(int(row['protection_'+field]) for field in ('binding_work','index_work','count_work'))
    assert int(row['protection_excluded_pairs'])<=int(row['protection_pair_tests'])
    assert int(row['protection_initial_eligible_moves'])<=int(row['protection_initial_raw_moves'])
    if truth.adopted:h.values(row,rebased_identity_total=truth.optimum[0],rebased_baseline_ua=truth.optimum[1])
    else:
        h.values(row,rebased_cut=MAX,mapping_work=0,rebase_work=0,builder_refresh_work=0)
    assert int(row['work'])==sum(int(row[k]) for k in ('search_command_work','mapping_work','rebase_work','builder_refresh_work','final_work'))
    assert int(row['search_command_work'])==sum(int(row[k]) for k in ('selector_work','context_work','preparation_work','search_work','bank_work','builder_work'))
    assert 0<int(row['final_work']) and int(row['work'])<=int(row['max_work'])
    for prefix in ('context_owner','local_owner','scratch','control','output','bank_controller','domain','query'):
        assert 0<=int(row[prefix+'_current_bytes'])<=int(row[prefix+'_peak_bytes'])<=int(row[prefix+'_limit_bytes'])
    starttext='\n'.join(line for line in output.splitlines() if line.startswith('rs_locus_round_protected_start '+dest+' '))
    actual=h.rows(starttext,'rs_locus_round_protected_start');assert len(actual)==starts
    for a,e in zip(actual,truth.records):h.values(a,**e)
    return resulting,before_version+delta,builder_version+delta

def bank_frames(path,carrier,roster,version,flat):
    saved=wire.decode(path.read_bytes());assert saved['header'][2:4]==(version,len(roster))
    assert len(saved['frames'])==len(roster)+1
    for i,(frame,expected) in enumerate(zip(saved['frames'],[carrier,*roster])):
        assert frame[0]==i and frame[2]==1
        assert h.decode(frame[3],flat)==expected,(path,i,expected)
    names=tuple(h.NAMES[i].encode() for i in sorted(PRIMARY));assert saved['members'][0]==names
    assert saved['header'][-2:]==h.score(carrier,flat)
    return saved

def good(r,folder,inputs,flat,storage,workers):
    starts=3 if workers==4 else 4;seed=73 if storage=='cdra' else 19
    a=Oracle(h.BASE,flat,A,seed,starts);b=Oracle(a.best,flat,B,seed+10,starts)
    assert (not flat and a.adopted and b.adopted) or (flat and not a.adopted)
    first=folder/'A.pb';second=folder/'B.pb';old=folder/'old.pb';saved=folder/'state.bank';state=folder/'state.builder';again=folder/'again.bank';again_builder=folder/'again.builder'
    program=setup(inputs,flat)+'rs_part_bank_stats(bank);rs_conditional_chart_builder_status(builder);'
    program+='rs_conditional_chart_search(old,builder,10000,100);rs_conditional_chart_status(old);rs_conditional_chart_accumulation_begin(builder,123,1,6,6,1000000000);rs_conditional_chart_accumulation_status(builder);'
    program+=command('A','carrier',False,seed,starts)+f'rs_checkpoint(A,{h.quote(first)});'
    program+=command('B','A',True,seed+10,starts)+f'rs_checkpoint(B,{h.quote(second)});'
    program+='rs_part_bank_stats(bank);rs_conditional_chart_builder_status(builder);rs_conditional_chart_status(old);rs_conditional_chart_accumulation_status(builder);'
    program+=f'rs_part_bank_checkpoint(bank,{h.quote(saved)});rs_conditional_chart_builder_checkpoint(builder,{h.quote(state)});'
    program+='rs_drop(carrier);rs_drop(A);rs_drop(B);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);rs_conditional_chart_finish(previous,old);rs_conditional_chart_drop(old);'
    program+=f'rs_checkpoint(previous,{h.quote(old)});rs_drop(previous);objects;'
    result=r.invoke(f'produce-{int(flat)}-{storage}-{workers}',program,storage,workers)
    initial=h.rows(result.stdout,'rs_part_bank_stats')[0];built=h.rows(result.stdout,'rs_conditional_chart_builder_status')[0]
    version=int(initial['bank_version']);builder_version=int(built['version']);roster=[outside()]
    roster,version,builder_version=round_row(result.stdout,'A',a,seed,starts,0,version,roster,builder_version)
    roster,version,builder_version=round_row(result.stdout,'B',b,seed+10,starts,1,version,roster,builder_version)
    assert read_pb(first,flat)==a.best and read_pb(second,flat)==b.best and read_pb(old,flat)==h.BASE
    bank_frames(saved,b.best,roster,version,flat)
    histories=h.rows(result.stdout,'rs_conditional_chart_status');assert len(histories)==2
    for key in ('version','work','prefixes_completed'):assert histories[0][key]==histories[1][key]
    streams=h.rows(result.stdout,'rs_conditional_chart_accumulation_status');assert len(streams)==2
    for key in ('next_rng_state','cumulative_work','batches_committed','sources_committed'):assert streams[0][key]==streams[1][key]
    h.values(h.one(result.stdout,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    restored=f'rs_part_bank_restore(bank,{h.quote(saved)});rs_conditional_chart_builder_restore(builder,bank,2,7,{h.quote(plan(b.best))},{h.quote(state)});'
    restored+=f'rs_part_bank_checkpoint(bank,{h.quote(again)});rs_conditional_chart_builder_checkpoint(builder,{h.quote(again_builder)});'
    restored+='rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'+h.load(second,'final')+'rs_score(final);rs_drop(final);objects;'
    fresh=r.invoke(f'restore-{int(flat)}-{storage}-{workers}',restored,storage,workers)
    bank_frames(again,b.best,roster,version,flat);assert saved.read_bytes()==again.read_bytes()
    h.values(h.one(fresh.stdout,'rs_score'),total=b.optimum[0],ua=b.optimum[1]);h.values(h.one(fresh.stdout,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)

def negatives(r,root,inputs):
    path=root/'forbidden.pb'
    # App359 remains the unprotected control: it may lose this optional mark
    # and must retain the old late all-marked rebase denial.
    old=command('forbidden','carrier',False,19,3).replace('rs_locus_round_protected(', 'rs_locus_round(')
    result=r.invoke('unprotected-optional-control',setup(inputs,optimal=True)+old+f'rs_checkpoint(forbidden,{h.quote(path)});',expected=1)
    assert 'conditional rebase lost a marked plan anchor' in result.stderr and '(code 5,' in result.stderr
    assert 'aggregate reserved limits exceed cap' not in result.stderr and '(code 4,' not in result.stderr
    assert not path.exists() and not h.rows(result.stdout,'rs_locus_round') and not h.rows(result.stdout,'rs_locus_round_start')
    assert not h.rows(result.stdout,'rs_locus_round_protected') and not h.rows(result.stdout,'rs_locus_round_protected_start')
    assert 'committed_commands=10;' in result.stderr
    result=r.invoke('stale-carrier-backing',setup(inputs)+command('adopted','carrier',False,19,1)+command('forbidden','carrier',False,29,3)+f'rs_checkpoint(forbidden,{h.quote(path)});',expected=1)
    assert 'RS local search SOURCE must be the current BANK carrier' in result.stderr and '(code 6,' in result.stderr
    assert not path.exists() and len(h.rows(result.stdout,'rs_locus_round_protected'))==1
    assert not any(line.startswith(('rs_locus_round_protected forbidden ','rs_locus_round_protected_start forbidden ')) for line in result.stdout.splitlines())
    malformed='help;'+setup(inputs)+ 'rs_locus_round_protected(forbidden,carrier,builder,clade("x",7),0,19);'
    result=r.invoke('malformed-whole-submission',malformed,workers=4,expected=1)
    assert not result.stdout and 'committed_commands=0;' in result.stderr

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True);parser.add_argument('--fixture',type=Path,required=True);parser.add_argument('--helpers',type=Path,required=True);args=parser.parse_args()
    sys.path.insert(0,str(args.helpers));global h,wire
    import test_larch3_rs_locus_search_cli as h
    import rs_part_bank_v2_oracle as wire
    from rs_scaffold_oracle import _fields
    h.FIELDS=_fields
    root=Path(tempfile.mkdtemp(prefix='ogi-protected360-cli-'));r=Runner(args,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:
            made=subprocess.run([str(args.fixture),'--emit',str(inputs)],stdout=out,stderr=err,timeout=90)
        assert made.returncode==0
        for flat in (False,True):
            assert read_pb(inputs/f'source-{int(flat)}.pb',flat)==h.BASE and read_pb(inputs/f'outside-{int(flat)}.pb',flat)==outside()
        for flat,storage,workers in itertools.product((False,True),('chain','cdra'),(1,4)):
            folder=root/f'{int(flat)}-{storage}-{workers}';folder.mkdir();good(r,folder,inputs,flat,storage,workers)
        negatives(r,root,inputs);assert r.children==19
    except BaseException:print(f'protected360_cli_failure_artifacts={root}',file=sys.stderr,flush=True);raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status='PASS',children=r.children,fixture_children=1,original_sites=51,full_roster_frames=True,backends=2,workers=2,forced_timing=False)))
if __name__=='__main__':main()
