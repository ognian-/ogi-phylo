#!/usr/bin/env python3
"""Root-only bounded App365 acquisition. Author has not imported or run it.

After review/install/local commit, Root seals the actual native/host closure,
drains native work and runs serially. Fresh BOTH verifier commands are emitted
for EVERY distinct full published PB even when a producer/validation gate fails.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import signal
import struct
import subprocess
import sys
import time

BASE = Path('/home/ogi-agent/github/ogi-phylo-results')
SMALL = BASE/'campaign327-larch359.0x2673kq/science/two-explicit-loci'
OBSERVATIONS = BASE/'campaign278-larch310.dcs6m8o_/seedtree-chart-optimize-positive-owned.pb'
VERIFIER = BASE/'campaign314-larch346.iajw9sa0/full-seed-session/verify-seed-session.py'
SANKOFF_VERIFIER = Path(__file__).resolve().with_name('verify_seedtree365.py')
FROZEN = (
    (SMALL/'second.bank',838561,'4d102b7e2032c00bfab392678eba34bfd7c611ed4424f2679ee59cc0d077e6b7'),
    (SMALL/'second.builder',1077649,'46464c52300914d60907bc4e7d0221a83b9fdc2569e5d7a321b9f50d0e41070c'),
    (SMALL/'two-loci-input.json',4352,'d65e99e0855e8f19ca0ca980fd8c72edc9ce9024e8ef7d12d8fbe0eb46d4ba73'),
    (OBSERVATIONS,279391,'f778843f7ddd628c53b5d6ce8df2bd4bdf151d5d1fec6ddd1bed77de82b8669f'),
    (VERIFIER,7034,'ee989b7e77a6b29def8b3bf2816c9bc473023407ba0f2d587743ed029e68f5ad'),
    (SANKOFF_VERIFIER,7809,'2fea2bcf60812eeb4da0c148fb2924584314bee2141ea1c47ab66708953214a5'),
    (BASE/'campaign303-larch335.pbfhi5_d/science_checkpoint_projection.py',3444,'a3b3fbef48031534c2d2dc622086f911f8d524032cb7fd8d4e83911d095a5fe1'),
    (BASE/'campaign275-larch307.5nhc_7f1/app307_pb_structural.py',4296,'e363d76177b8dbee6844e9dccf8f8fa4940d54f7f6d82b076f24eaa4cc8c132a'),
    (Path('/home/ogi-agent/github/ogi-phylo/tests/rs_part_bank_round_oracle.py'),17665,'995b751485a5011d41c4ef7713602894fcf653c50664fc8eb12704a192ef6be3'),
)
WORK = 10000000000
MIB = 1 << 20
COHORTS = (('factored-w1',1,True),('factored-w4',4,True),('dense-w1',1,False))
MODES = ('legacy','stepped','prefix','resume')
SEMANTIC = '''outcome stop initial_rng_state attempted_rng_state next_rng_state rng_draws
 starts_attempted starts_finished start_duplicates endpoint_duplicates sweeps_attempted sweeps_completed
 strict_steps plateaus moves_scored keys key_bytes visited_duplicates donors best_donor topology_rebuilds
 endpoint_materializations score ua_score prepared retained retained_is_seed completed
 improved no_eligible cancelled stop_error_code seed_verified seed_total seed_ua'''.split()
PROTECTION = '''requested unique relevant trivial initial_raw_moves initial_eligible_moves current_raw_moves
 current_eligible_moves rebuilds pair_tests excluded_pairs enabled bound counts_complete raw_empty no_eligible cancelled'''.split()
SEARCH_PHASES = 'seed_work start_work sweep_work key_work publication_work'.split()
# Root S02: held logical execution history remains exact; physical pool/layout
# maxima and call-local timing remain raw observations, never equality oracles.
EXECUTION_DURABLE = '''workers_requested workers_used parallel_tiles serial_tiles serial_tail_tiles
 submitted succeeded failed planning_work kernel_work reduction_work joins drains
 attempted prepared completed cancelled serial_fallback joined drained'''.split()
EXECUTION_PHYSICAL = '''lanes_peak peak_active_jobs scratch_peak_bytes runtime_control_bytes
 runtime_stack_bytes total_ns'''.split()


def digest(path):
    path = Path(path).resolve(strict=True)
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(MIB),b''):
            h.update(block)
    return dict(path=str(path),bytes=path.stat().st_size,sha256=h.hexdigest())


def write(path,value):
    with Path(path).open('x') as stream:
        if isinstance(value,str):
            stream.write(value)
        else:
            json.dump(value,stream,indent=2);stream.write('\n')


def same_bytes(a,b):
    a,b=Path(a),Path(b)
    if a.stat().st_size!=b.stat().st_size:
        return False
    with a.open('rb') as left,b.open('rb') as right:
        while True:
            x,y=left.read(MIB),right.read(MIB)
            if x!=y:
                return False
            if not x:
                return True


def one(rows,phase,event=None):
    found=[r for r in rows if r['phase']==phase and (event is None or r['event']==event)]
    assert len(found)==1,(phase,event,len(found))
    return found[0]


def clean(row):
    return {k:v for k,v in row.items() if k!='event'}


def selected(row,keys):
    return {k:row[k] for k in keys}


def child_limits():
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    resource.setrlimit(resource.RLIMIT_AS,(16<<30,16<<30))


def run(directory,label,argv,invocation):
    # Closed App364 process-control pattern; serial and raw failures preserved.
    before=resource.getrusage(resource.RUSAGE_CHILDREN);started=time.monotonic()
    process=subprocess.Popen(list(map(str,argv)),stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,start_new_session=True,preexec_fn=child_limits)
    caught=None
    try:
        out,err=process.communicate(timeout=1800)
    except BaseException as error:
        caught=error
        try:
            os.killpg(process.pid,signal.SIGTERM)
            out,err=process.communicate(timeout=5)
        except BaseException:
            try:
                os.killpg(process.pid,signal.SIGKILL)
            except ProcessLookupError:
                pass
            out,err=process.communicate()
    after=resource.getrusage(resource.RUSAGE_CHILDREN)
    stdout,stderr=directory/(label+'.stdout'),directory/(label+'.stderr')
    stdout.write_bytes(out);stderr.write_bytes(err)
    status=dict(argv=list(map(str,argv)),invocation=invocation,pid=process.pid,exit_code=process.returncode,
        termination='normal' if caught is None else type(caught).__name__,wall_seconds=time.monotonic()-started,
        child_user_seconds=after.ru_utime-before.ru_utime,child_system_seconds=after.ru_stime-before.ru_stime,
        child_peak_rss_kib=after.ru_maxrss,peak_scope='Cumulative child high-water; nonadditive.',
        stdout=digest(stdout),stderr=digest(stderr),stderr_empty=not err)
    write(directory/(label+'.json'),status)
    rows=[]
    parse_error=None
    try:
        rows=[json.loads(line) for line in out.decode().splitlines() if line.startswith('{')]
    except (UnicodeError,ValueError) as error:
        parse_error=repr(error)
    if parse_error:
        status['parse_error']=parse_error
    # A failed native arm remains data; acquisition still plans its extant PBs.
    return rows,status


def frames(path,destination):
    """Closed App364/C330 bounded BANK-v2 framing; no scoring or new wire parser."""
    assert Path(path).stat().st_size<=1<<30
    data=Path(path).read_bytes();at=0
    def raw(size):
        nonlocal at
        assert 0<=size<=len(data)-at
        answer=data[at:at+size];at+=size;return answer
    def word():
        return struct.unpack('<Q',raw(8))[0]
    assert raw(8)==b'L3PBANK\0'
    header=tuple(word() for _ in range(17));assert header[0:2]==(2,1) and header[3]<=64
    mode,count,total=word(),word(),word();assert mode==1 and 1<=count<=65 and 1<=total<=100000
    partitions=tuple(tuple(word() for _ in range(6)) for _ in range(count))
    members=[]
    for _ in range(3):
        count=word();assert 1<=count<=header[10]
        members.append(tuple(raw(word()).hex() for _ in range(count)))
    roster=[]
    for ordinal in range(header[3]+1):
        actual,normalization,objective,size=word(),word(),word(),word()
        assert actual==ordinal and normalization in (0,1,2) and objective==1
        target=destination/f'bank-frame-{ordinal}.pb'
        with target.open('xb') as stream:
            stream.write(raw(size))
        roster.append(digest(target))
    assert raw(8)==b'L3PBEND\0' and at==len(data)
    return dict(header=header,partitions=partitions,members=members,roster=roster)


def plan_verification(root,arms):
    unique=[]
    expectations={}
    for arm in arms.values():
        for r in arm['rows']:
            if r['phase']=='published_pb':
                expectations[str(arm['directory']/(r['event']+'.pb'))]=dict(
                    arm=arm['label'],event=r['event'],total=r['total'],ua=r['ua'])
    # Includes seed, donor, best and fresh BASIS PBs and every extracted original
    # BANK frame. All aliases are matched using complete bytes, never a digest.
    for payload in sorted(root.rglob('*.pb')):
        previous=next((p for p in unique if same_bytes(p['path'],payload)),None)
        if previous is None:
            previous=digest(payload);previous.update(aliases=[],native_final_expectations=[])
            previous['commands']=dict(
                original_observations_and_independent_fixed_binary_fitch=
                    list(map(str,[sys.executable,'-I','-B',VERIFIER,OBSERVATIONS,payload])),
                original_observations_and_independent_whole_sankoff=
                    list(map(str,[sys.executable,'-I','-B',SANKOFF_VERIFIER,OBSERVATIONS,payload])))
            previous['expected_verifier_status']='PASS_EXACT_DOMAIN_AND_INDEPENDENT_WHOLE_SCORES'
            previous['required_sankoff_method']='FOUR_STATE_WEIGHTED_SANKOFF'
            unique.append(previous)
        previous['aliases'].append(str(payload))
        if str(payload) in expectations:
            previous['native_final_expectations'].append(expectations[str(payload)])
    write(root/'verification-plan.json',dict(status='PENDING_ROOT_BOTH_FRESH_VERDICTS',payloads=unique,
        geometry=dict(leaves=597,sites=29903,classes=1110,all_leaf_site_masks=17852091),
        alias_policy='Only complete current-acquisition PB byte equality deduplicates. EVERY distinct seed/BASIS/best/donor/extracted BANK PB stays covered.',
        requirement='Run BOTH commands per distinct payload serially in separate fresh verifier executions under the Root reserved closure. The CLOSED C314 command truthfully supplies original-observation identity plus independent fixed-binary Fitch. The new pinned wrapper must report FOUR_STATE_WEIGHTED_SANKOFF and actually execute CLOSED score() for every original class/site. Require both exact-domain PASSes, actual full Sankoff TOTAL/UA, and compare ALL native_final_expectations. Historical PASS is never evidence for this acquisition.'))
    return unique


def check_execution_rows(a):
    previous_submitted=None if a['mode']=='resume' else 0
    for e in (r for r in a['rows'] if r['phase']=='execution'):
        held=one(a['rows'],'search',e['event'])
        new_submissions=0 if previous_submitted is None else e['submitted']-previous_submitted
        assert new_submissions>=0
        previous_submitted=e['submitted']
        # Configuration/status/runtime observations may exist before the
        # first numerical lease. Serial execution also need not emit a wholly
        # zero report. Bound actual concurrency and jobs, not idle metadata.
        workers=a['workers']
        assert e['workers_requested'] in (0,workers)
        assert 0<=e['workers_used']<=workers and 0<=e['lanes_peak']<=workers
        assert e['submitted']==e['succeeded'] and e['failed']==e['cancelled']==0
        assert e['joins']==e['drains'] and e['serial_tail_tiles']<=e['serial_tiles']
        assert e['runtime_stack_bytes']<=e['runtime_control_bytes']
        assert 0<=e['peak_active_jobs']<=e['workers_used']
        assert sum(e[k] for k in ('planning_work','kernel_work','reduction_work'))<=held['work']
        if e['prepared']:
            assert e['workers_requested']==workers
        if workers==1:
            assert e['parallel_tiles']==e['submitted']==0
        if e['submitted']:
            assert e['joined'] and e['drained']
            assert 1<=e['workers_used']<=workers
            assert e['parallel_tiles']>0 and e['joins']>=e['parallel_tiles']
            # Closed aggregate controls require joined ownership at a prefix;
            # their full-operation status checks apply at a complete search.
            # Every raw status flag remains exact durable history at pauses.
            if held['completed']:
                assert all(e[k] for k in ('attempted','prepared','completed'))
        # Restored durable counts establish a baseline, not newly run jobs.
        # Physical positives are required only after actual new submissions in
        # this process; restored/re-save observations may physically be zero.
        if new_submissions:
            assert 1<=e['lanes_peak']<=workers
            assert 1<=e['peak_active_jobs']<=min(e['workers_used'],e['lanes_peak'])


def check_arm(a):
    rows=a['rows'];mode=a['mode'];status=a['child']
    assert status['exit_code']==0 and status['stderr_empty'] and 'parse_error' not in status,('native failed',a['label'],status)
    assert one(rows,'native_end')['result']==0
    p=one(rows,'policy')
    expected=dict(workers=a['workers'],factor=int(a['factor']),locus=a['locus'],starts=2,max_sweeps=3,
        perturbations=1,max_nodes=23,max_moves=512,max_trials=512,max_keys=32,max_donors=2,
        configured_tile=16,context_tile=16,max_work=WORK,role_limit=64*MIB,io_limit=1<<30,outer_transaction_continuation=0)
    assert all(p[k]==v for k,v in expected.items()),('policy differs',a['label'],p)
    assert p['pid']==status['pid']
    provenance=one(rows,'provenance')
    assert all(provenance[k] for k in ('integrity_checked','snapshot_matched','restored'))
    ports=[r for r in rows if r['phase']=='protected_port'];assert len(ports)==4
    assert all(r['exact'] and (r['leaves'],r['sites'],r['classes'],r['masks'])==(597,29903,1110,17852091)
               for r in rows if r['phase']=='identity')
    assert one(rows,'input_domains_retired')['wrappers_and_providers']==1
    assert all(r['current']==0 for r in rows if r['phase']=='budget' and r['event']=='all_wrappers_retired')
    check_execution_rows(a)
    published=[r for r in rows if r['phase']=='published_pb']
    assert all(r['verified'] and r['published'] and r['classes']==1110 and
        (r['total'],r['ua'])==(r['reload_total'],r['reload_ua']) for r in published)
    if mode!='resume':
        preparation=one(rows,'patterns','input_preparation')
        assert preparation['prepared'] and not preparation['cancelled']
        assert preparation['classes']==preparation['active_classes']+preparation['invariant_classes']==1110
        assert 0<preparation['numeric_tile_classes']<=min(16,preparation['active_classes'])
        if a['factor']:
            assert preparation['enabled'] and 0<preparation['active_classes']<1110
            assert preparation['classification_work']>0 and preparation['mask_reads']>0
        else:
            assert not preparation['enabled'] and preparation['active_classes']==1110 and preparation['invariant_classes']==0
            assert all(preparation[k]==0 for k in ('constant_total','classification_work','mask_reads','copy_bytes','capacity_bytes'))
    if mode in ('stepped','prefix'):
        paused=one(rows,'session','paused');search=one(rows,'search','paused')
        assert paused['paused'] and search['starts_finished']==search['starts_attempted']==1
        for phase in ('session','owned_context','owned_preparation','search','patterns','execution','protection'):
            assert clean(one(rows,phase,'begun'))==clean(one(rows,phase,'zero')),(phase,'quota zero changed observable state')
        assert [clean(r) for r in rows if r['phase']=='start' and r['event']=='begun']==[clean(r) for r in rows if r['phase']=='start' and r['event']=='zero']
        for phase in ('session','owned_context','owned_preparation','search','patterns','execution','protection'):
            assert clean(one(rows,phase,'paused'))==clean(one(rows,phase,'saved'))==clean(one(rows,phase,'after_save')),(phase,'save changed live state')
        assert [clean(r) for r in rows if r['phase']=='start' and r['event']=='paused']==[clean(r) for r in rows if r['phase']=='start' and r['event']=='after_save']
        saved=one(rows,'persistence','saved');assert saved['published'] and saved['completed'] and not saved['restored']
    if mode=='prefix':
        return
    if mode=='resume':
        restored=one(rows,'persistence','restored');assert all(restored[k] for k in ('completed','restored','integrity_checked','carrier_matched'))
        assert not restored['published'], 'restore must not report archive-write publication'
        assert restored['witness_work']>0 and restored['context_work']>0
        assert one(rows,'persistence','unchanged_resave')['published']
        assert one(rows,'session','restored')['paused']
        # BASIS has exact full observation identity but a different topology.
        assert not same_bytes(a['directory']/'basis.topology',a['prefix_directory']/'seed.topology')
        assert same_bytes(a['directory']/'unchanged.session',a['prefix_directory']/'paused.session'), 'opaque canonical paused-state roundtrip differs'
    final=one(rows,'search','final')
    assert final['prepared'] and final['retained'] and final['seed_verified'] and not final['cancelled']
    assert final['starts_attempted']==final['starts_finished']==2
    assert final['stop_error_code']==0 and final['stop'] in (0,1),('hard terminal stop',a['label'],final)
    assert final['donors']<=2 and 0<final['moves_scored']<=512
    assert final['work']<=WORK and all(final[k]<=final['work'] for k in SEARCH_PHASES)
    starts=[r for r in rows if r['phase']=='start' and r['event']=='final']
    assert [r['index'] for r in starts]==[0,1] and all(r['attempted'] and r['verified'] for r in starts)
    assert starts[-1]['next_rng_state']==final['next_rng_state']
    assert {r['event'] for r in published}>=({'basis','best'} if mode=='resume' else {'seed','best'})
    for i in range(final['donors']):
        assert any(r['event']==f'donor-{i}' for r in published)
    if mode=='legacy':
        assert one(rows,'legacy_call')['matches_report']
    else:
        own=one(rows,'session','final');assert own['finished'] and own['max_work']==WORK
        assert own['setup_work']+final['work']<=WORK
        assert one(rows,'owned_wrappers_retired')['session_and_collection']
        live=[r for r in rows if r['phase']=='budget' and r['event']=='aliases_live']
        assert {r['role'] for r in live}=={'observations','context','owner','scratch','control','output','io'}
        assert next(r for r in live if r['role']=='observations')['current']>0
    a['final']=final


def compare_final(a,b):
    assert selected(a['final'],SEMANTIC)==selected(b['final'],SEMANTIC),('search history differs',a['label'],b['label'])
    for phase in ('start','protection'):
        left=[r for r in a['rows'] if r['phase']==phase and r['event']=='final']
        right=[r for r in b['rows'] if r['phase']==phase and r['event']=='final']
        assert ([selected(r,PROTECTION) for r in left] if phase=='protection' else [clean(r) for r in left])==(
            [selected(r,PROTECTION) for r in right] if phase=='protection' else [clean(r) for r in right]),(phase,a['label'],b['label'])
    names=['best']+[f'donor-{i}' for i in range(a['final']['donors'])]
    for name in names:
        for suffix in ('.pb','.topology'):
            assert same_bytes(a['directory']/(name+suffix),b['directory']/(name+suffix)),('ordered published witness differs',name,a['label'],b['label'])


def main():
    if not __debug__:
        raise RuntimeError('assertions must stay enabled')
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('adapter','closure-note','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=args.output.resolve();root.mkdir(parents=True,exist_ok=False)
    started=time.monotonic()
    for p,size,sha in FROZEN:
        actual=digest(p);assert (actual['bytes'],actual['sha256'])==(size,sha),('frozen input/helper changed',actual)
    pins=[digest(p) for p in sorted(set([args.adapter,args.closure_note,Path(__file__),Path(sys.executable)]+[p for p,_,_ in FROZEN]),key=str)]
    write(root/'input-pins.json',pins)
    metadata=json.loads((SMALL/'two-loci-input.json').read_text())
    assert (metadata['leaves'],metadata['sites'],metadata['classes'])==(597,29903,1110)
    text='APP365_PLAN 1 597 29903 1110 8 9 '+str(len(metadata['marked_ports']))+'\n'
    for p in metadata['marked_ports']:
        assert p['role'] in ('M','O') and 1<=len(p['members'])<=64
        assert all('\n' not in v and 0<len(v.encode())<1023 for v in p['members'])
        text+=p['role']+' '+str(len(p['members']))+'\n'+'\n'.join(p['members'])+'\n'
    plan=root/'plan.txt';write(plan,text)
    extracted=root/'input-roster';extracted.mkdir();roster=frames(SMALL/'second.bank',extracted)
    assert len(roster['roster'])>=2
    basis=Path(roster['roster'][1]['path'])
    write(root/'input-roster.json',roster)
    commands={};arms={}
    for cohort,workers,factor in COHORTS:
        for locus in (0,1):
            prefix=root/f'{cohort}-locus{locus}-prefix'
            for mode in MODES:
                label=f'{cohort}-locus{locus}-{mode}';directory=root/label
                commands[label]=list(map(str,[args.adapter,mode,SMALL/'second.bank',SMALL/'second.builder',plan,directory,
                    workers,int(factor),locus,prefix if mode=='resume' else '-',basis if mode=='resume' else '-']))
                arms[label]=dict(label=label,directory=directory,prefix_directory=prefix,workers=workers,factor=factor,locus=locus,mode=mode)
    write(root/'frozen-protocol.json',dict(status='FROZEN_BEFORE_NATIVE',commands=commands,
        source_first_completed_utc='2026-11-08T20:45:58.089907+00:00',order=list(commands),geometry=dict(leaves=597,sites=29903,classes=1110,masks=17852091),
        comparisons='Per-locus legacy one-shot / owned complete-start steps / fresh-exec BASIS restore; factor workers1/4 plus explicit dense worker1.',
        bounded_scope='Two independent protected local sessions selected from actual frozen BANK carrier and ordinary builder PLAN. No outer BANK/builder transaction publication or resume.',
        key_visibility='Published canonical topology order + full public histories; hidden ordered visited keys covered opaquely by exact save/fresh-restore/immediate-resave bytes and continuation, not direct per-key inspection.',
        execution_durable_comparison_fields=EXECUTION_DURABLE,execution_physical_noncomparison_fields=EXECUTION_PHYSICAL,
        closure_note=digest(args.closure_note)))
    for invocation,(label,a) in enumerate(arms.items(),1):
        a['directory'].mkdir();a['rows'],a['child']=run(root,label,commands[label],invocation)
    unique=plan_verification(root,arms)
    write(root/'captured-arms.json',dict(status='CAPTURED_NO_SCIENTIFIC_QUALIFICATION',
        arms={k:dict(child=a['child'],rows=a['rows']) for k,a in arms.items()}))
    try:
        for a in arms.values():
            check_arm(a)
        # Each run() performs one new Popen. Numeric PIDs can be reused after
        # exit; the ordered launch receipts and exact argv bind all24 calls.
        assert len(arms)==24
        for invocation,(label,a) in enumerate(arms.items(),1):
            assert a['child']['invocation']==invocation and a['child']['argv']==commands[label]
            assert a['child']['termination']=='normal'
        for locus in (0,1):
            ref=arms[f'factored-w1-locus{locus}-legacy']
            for cohort,_,_ in COHORTS:
                for mode in ('legacy','stepped','resume'):
                    compare_final(ref,arms[f'{cohort}-locus{locus}-{mode}'])
                prefix=arms[f'{cohort}-locus{locus}-prefix'];resume=arms[f'{cohort}-locus{locus}-resume']
                # Root S02: exact durable history, with only physical execution
                # maxima/timing excluded. The opaque archive gate stays strict.
                for phase in ('session','owned_context','owned_preparation','search','patterns','protection'):
                    assert clean(one(prefix['rows'],phase,'after_save'))==clean(one(resume['rows'],phase,'restored')),(cohort,locus,phase,'held boundary differs')
                assert selected(one(prefix['rows'],'execution','after_save'),EXECUTION_DURABLE)==selected(
                    one(resume['rows'],'execution','restored'),EXECUTION_DURABLE),(cohort,locus,'held logical execution history differs')
                assert [clean(r) for r in prefix['rows'] if r['phase']=='start' and r['event']=='after_save']==[
                    clean(r) for r in resume['rows'] if r['phase']=='start' and r['event']=='restored']
        identities=[a['directory']/'source.identity' for a in arms.values() if a['mode']!='resume']
        assert all(same_bytes(identities[0],p) for p in identities)
        assert all(digest(p['path'])==p for p in pins),'pinned closure/input changed'
    except (AssertionError,KeyError,IndexError,OSError) as error:
        write(root/'validation-failure.json',dict(status='FAIL_NO_QUALIFICATION',failure=repr(error),
            verification_plan=str(root/'verification-plan.json'),instructions='Preserve every output and failure. Run all fresh BOTH scientific gates for extant full PBs. A failed byte/history/completeness gate remains a failure pending Root diagnosis; never assume a new oracle from producer output.'))
        raise
    costs={}
    for label,a in arms.items():
        rows=a['rows'];costs[label]=dict(child=a['child'],
            phase_rows=[r for r in rows if r['phase'] in ('input_preparation','owned_begin_wall','session','owned_context','owned_preparation','search','persistence','finish_wall','budget','native_end','patterns','execution')],
            note='Setup, input preparation, held search, new finish whole gates, persistence/reconstruction, checkpoint publication and host/verifier time are separate. Search WORK is not required to equal legacy. Reused runtime/scratch maxima and cumulative child RSS are nonadditive. Declared provider peaks include headers/overlap; every final current value must be zero.')
    write(root/'acquisition-result.json',dict(status='ACQUISITION_PASS_PENDING_BOTH_FRESH_SCIENTIFIC_VERDICTS',scientific_qualification=False,
        bounded_complete_starts=2,local_sessions=2,global_search_complete=False,outer_transaction_continuation=False,
        exact_ordered_published_witnesses_and_public_history=True,opaque_checkpoint_roundtrip=True,
        distinct_current_full_payloads=len(unique),costs=costs,host_total_seconds=time.monotonic()-started,
        verification_plan=str(root/'verification-plan.json'),closure_note=digest(args.closure_note),
        scope='No fixed score, gain, timing win, CPU overlap/job count, biological improvement, global convergence, STARTMAT/fullRS/parity or campaign qualification claim. Sweep-limit incompleteness stays explicit.'))


if __name__=='__main__':
    main()
