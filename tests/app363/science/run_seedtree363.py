#!/usr/bin/env python3
"""Root-only paired acquisition; run after source review/commit/native drainage.

Reuses the reviewed C330 framing and byte utilities without invoking its main.
Scientific commands are planned, never silently promoted from historical PASSes.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import runpy
import signal
import subprocess
import sys
import time

BASE = Path('/home/ogi-agent/github/ogi-phylo-results')
HELD = BASE/'campaign330-larch362.gdudrskt/originals/App/science/run_trajectory362.py'
SMALL = BASE/'campaign327-larch359.0x2673kq/science/two-explicit-loci'
OBSERVATIONS = BASE/'campaign278-larch310.dcs6m8o_/seedtree-chart-optimize-positive-owned.pb'
VERIFIER = BASE/'campaign314-larch346.iajw9sa0/full-seed-session/verify-seed-session.py'
FROZEN = (
    (HELD, 13308, 'e98fe24c9be9577db8b1b4fadedd6493111aca9bbc1c9cbed8a647e43db06332'),
    (SMALL/'second.bank', 838561, '4d102b7e2032c00bfab392678eba34bfd7c611ed4424f2679ee59cc0d077e6b7'),
    (SMALL/'second.builder', 1077649, '46464c52300914d60907bc4e7d0221a83b9fdc2569e5d7a321b9f50d0e41070c'),
    (SMALL/'two-loci-input.json', 4352, 'd65e99e0855e8f19ca0ca980fd8c72edc9ce9024e8ef7d12d8fbe0eb46d4ba73'),
    (OBSERVATIONS, 279391, 'f778843f7ddd628c53b5d6ce8df2bd4bdf151d5d1fec6ddd1bed77de82b8669f'),
    (VERIFIER, 7034, 'ee989b7e77a6b29def8b3bf2816c9bc473023407ba0f2d587743ed029e68f5ad'),
    (BASE/'campaign303-larch335.pbfhi5_d/science_checkpoint_projection.py', 3444, 'a3b3fbef48031534c2d2dc622086f911f8d524032cb7fd8d4e83911d095a5fe1'),
    (BASE/'campaign275-larch307.5nhc_7f1/app307_pb_structural.py', 4296, 'e363d76177b8dbee6844e9dccf8f8fa4940d54f7f6d82b076f24eaa4cc8c132a'),
    (Path('/home/ogi-agent/github/ogi-phylo/tests/rs_part_bank_round_oracle.py'), 17665, '995b751485a5011d41c4ef7713602894fcf653c50664fc8eb12704a192ef6be3'),
)
WORK = 10000000000
TRAJECTORY_EQUAL = '''outcome stop loci_attempted loci_committed loci_completed loci_published moves_scored
donors_staged donors_published adoptions_staged adoptions_published seed_reuses context_reuses index_rebuilds
score ua_score initial_rng_state attempted_rng_state private_rng_state next_rng_state published domains_committed
requested_prefix_completed no_eligible cancelled seed_verified final_verified locus_limit_stop global_search_complete'''.split()
LOCUS_COSTS = set('work index_work round_work context_work preparation_work search_work bank_work builder_work mapping_work rebase_work refresh_work verification_work'.split())

def pin(path):
    path = Path(path).resolve(strict=True)
    payload = path.read_bytes()
    return dict(path=str(path), bytes=len(payload), sha256=hashlib.sha256(payload).hexdigest())

def one(rows, phase):
    selected = [r for r in rows if r['phase'] == phase]
    assert len(selected) == 1, (phase, len(selected))
    return selected[0]

def run(directory, label, argv, write, digest, child_limits):
    """C330 process control, with timeout/interruption outputs retained too."""
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    started = time.monotonic()
    process = subprocess.Popen(list(map(str, argv)), stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True, preexec_fn=child_limits)
    caught = None
    try:
        out, err = process.communicate(timeout=1800)
    except BaseException as error:
        caught = error
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        out, err = process.communicate()
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    stdout, stderr = directory/(label+'.stdout'), directory/(label+'.stderr')
    stdout.write_bytes(out); stderr.write_bytes(err)
    write(directory/(label+'.json'), dict(argv=list(map(str, argv)), exit_code=process.returncode,
        termination='normal' if caught is None else type(caught).__name__, wall_seconds=time.monotonic()-started,
        child_user_seconds=after.ru_utime-before.ru_utime, child_system_seconds=after.ru_stime-before.ru_stime,
        child_peak_rss_kib=after.ru_maxrss,
        peak_scope='cumulative child high-water since runner start; nonadditive; no phase-local kernel RSS claim',
        stdout=digest(stdout), stderr=digest(stderr)))
    if caught is not None:
        raise caught
    assert process.returncode == 0 and not err, (label, process.returncode, err.decode(errors='replace'))
    rows = [json.loads(line) for line in out.decode().splitlines() if line.startswith('{')]
    assert rows and rows[-1]['phase'] == 'workspace_destroyed'
    assert rows[-1]['main_current_bytes'] == rows[-1]['result'] == 0
    return rows

def check_arm(rows, workers):
    t = one(rows, 'trajectory')
    assert t['published'] == t['domains_committed'] == t['requested_prefix_completed'] == 1
    assert t['seed_verified'] == t['final_verified'] == t['locus_limit_stop'] == 1
    assert not t['global_search_complete'] and not t['cancelled']
    assert all(t[k] == 2 for k in ('loci_attempted','loci_committed','loci_completed','loci_published'))
    assert t['work'] == sum(t[k] for k in ('seed_work','index_work','selector_work','locus_work','final_work','publication_work'))
    assert t['work'] <= t['max_work'] == WORK and t['moves_scored'] <= 512 and t['donors_staged'] <= 2
    assert t['donors_published'] <= 2
    restore = one(rows, 'builder_restore')
    assert all(restore[k] for k in ('integrity_checked','snapshot_matched','restored'))
    checkpoint = one(rows, 'owned_checkpoint_after_domain_retirement')
    assert checkpoint['verified'] and checkpoint['classes'] == 1110
    assert (checkpoint['total'], checkpoint['ua']) == (checkpoint['reload_total'], checkpoint['reload_ua']) == (t['score'], t['ua_score'])
    assert all(one(rows, 'published_handles_retired')[key] for key in ('bank','builder','output'))
    loci = [r for r in rows if r['phase'] == 'selected_locus']
    executions = [r for r in rows if r['phase'] == 'locus_execution']
    assert len(loci) == len(executions) == 2 and [r['ordinal'] for r in loci] == [0,1]
    assert sum(r['moves'] for r in loci) == t['moves_scored']
    assert sum(r['donors'] for r in loci) == t['donors_staged']
    for locus, e in zip(loci, executions):
        assert e['ordinal'] == locus['ordinal']
        assert locus['attempted'] and locus['committed'] and locus['completed']
        assert locus['raw_eligible_loci'] == locus['eligible_loci']+locus['metadata_excluded_loci']
        assert 2*locus['raw_eligible_loci'] == locus['admitted_slots']+locus['metadata_excluded_slots']
        phases = ('context_work','preparation_work','search_work','bank_work','builder_work','mapping_work','rebase_work','refresh_work','verification_work')
        assert sum(locus[k] for k in phases) <= locus['round_work'] <= locus['work']
        if workers == 1:
            assert all(value == 0 for key, value in e.items() if key not in ('phase','ordinal')), e
            continue
        assert e['workers_requested'] == 4 and 1 <= e['workers_used'] <= 4 and 1 <= e['lanes_peak'] <= 4
        assert e['submitted'] == e['succeeded'] and e['failed'] == e['cancelled'] == 0
        assert e['serial_tail_tiles'] <= e['serial_tiles'] and e['joins'] == e['drains']
        assert e['runtime_stack_bytes'] <= e['runtime_control_bytes']
        assert sum(e[k] for k in ('planning_work','kernel_work','reduction_work')) <= locus['search_work']
        if e['submitted']:
            assert all(e[k] for k in ('attempted','prepared','completed','joined','drained'))
            assert e['parallel_tiles'] > 0 and e['joins'] >= e['parallel_tiles']
            assert 1 <= e['peak_active_jobs'] <= min(e['workers_used'],e['lanes_peak'])
    if workers == 4:
        assert sum(e['submitted'] for e in executions) > 0, 'request did not exercise accepted parallel jobs'
    budgets = [r for r in rows if r['phase'] == 'trajectory_budget']
    assert len(budgets) == 9 and len({r['role'] for r in budgets}) == 9
    for b in budgets:
        assert 0 <= b['current_bytes'] <= b['peak_bytes'] <= b['limit_bytes']
        if b['role'] == 'control':
            # The copied report is captured before the reused pool destructor,
            # not a live post-return query of its departed local provider.
            assert b['current_bytes'] == max(e['runtime_control_bytes'] for e in executions), ('pre-pool-destruction control snapshot differs from one actual reused runtime', b)
        elif b['role'] in ('index','context_owner','local_owner','scratch','query'):
            assert b['current_bytes'] == 0, ('nonruntime temporary owner retained in report snapshot', b)
    return t, loci, executions, budgets

def main():
    if not __debug__:
        raise RuntimeError('assertions must remain enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('adapter','ogi-phylo','verify-fitch','closure-note','output'):
        parser.add_argument('--'+name, type=Path, required=True)
    args = parser.parse_args()
    root = args.output; root.mkdir(parents=True, exist_ok=False)
    host_started = time.monotonic()
    # Hash before executing even the held inert helper namespace.
    for path, size, sha in FROZEN:
        actual = pin(path)
        assert (actual['bytes'],actual['sha256']) == (size,sha), ('frozen predecessor input/helper changed',actual)
    held = runpy.run_path(str(HELD), run_name='held_c330_science_utilities')
    digest, write, same_bytes, frames = (held[k] for k in ('digest','write','same_bytes','frames'))
    inputs = [args.adapter,args.ogi_phylo,args.verify_fitch,args.closure_note,Path(__file__),Path(sys.executable)] + [p for p,_,_ in FROZEN]
    pins = [digest(path) for path in sorted(set(inputs), key=str)]
    write(root/'input-pins.json', pins)
    metadata = json.loads((SMALL/'two-loci-input.json').read_text())
    assert (metadata['leaves'],metadata['sites'],metadata['classes']) == (597,29903,1110)
    text = 'APP362_PLAN 1 597 29903 1110 8 9 '+str(len(metadata['marked_ports']))+'\n'
    for port in metadata['marked_ports']:
        assert port['role'] in ('M','O') and 1 <= len(port['members']) <= 64
        assert all('\n' not in n and 0 < len(n.encode()) < 1023 for n in port['members'])
        text += port['role']+' '+str(len(port['members']))+'\n'+'\n'.join(port['members'])+'\n'
    plan = root/'plan.txt'; write(plan,text)
    commands = {str(w):list(map(str,[args.adapter,SMALL/'second.bank',SMALL/'second.builder',plan,root/f'workers{w}',w])) for w in (1,4)}
    write(root/'frozen-protocol.json',dict(status='FROZEN_BEFORE_NATIVE',order=[1,4],commands=commands,
        inputs=dict(leaves=597,sites=29903,classes=1110,band=[8,9]),
        limits=dict(seed=19,starts=2,max_loci=2,max_sweeps=3,perturbations=1,max_nodes=23,max_moves=512,max_trials=512,max_keys=32,max_donors=2,tile=64,WORK=WORK),
        exact_trajectory_fields=TRAJECTORY_EQUAL,locus_noncomparison_fields=sorted(LOCUS_COSTS),
        require_complete_bounded_prefix=True,require_locus_limit=True,require_actual_submitted_jobs=True,
        control_snapshot='Captured before reused pool destruction; current equals max actual runtime_control_bytes, never sum.',
        local_control_postreturn_observation='Not exposed by science API; real release checked by separate current independent lifecycle tests.',
        whole_artifacts=['final.pb','final.bank','final.builder'],native_closure_note=digest(args.closure_note),
        scientific_status='BOTH_FRESH_VERDICTS_REQUIRED_PER_DISTINCT_FULL_PAYLOAD'))
    prep_seconds = time.monotonic()-host_started
    arms = {}
    for workers in (1,4):
        directory = root/f'workers{workers}'; directory.mkdir()
        rows = run(root,f'workers{workers}',commands[str(workers)],write,digest,held['child_limits'])
        t,loci,execution,budgets = check_arm(rows,workers)
        arms[workers] = dict(directory=directory,rows=rows,trajectory=t,loci=loci,execution=execution,budgets=budgets)
    left,right = arms[1],arms[4]
    assert {k:left['trajectory'][k] for k in TRAJECTORY_EQUAL} == {k:right['trajectory'][k] for k in TRAJECTORY_EQUAL}, 'actual trajectory differs'
    assert [{k:v for k,v in r.items() if k not in LOCUS_COSTS} for r in left['loci']] == [{k:v for k,v in r.items() if k not in LOCUS_COSTS} for r in right['loci']], 'selected-locus outcomes/endpoints/RNG differ'
    for phase in ('final_PLAN','published_boundary'):
        assert one(left['rows'],phase) == one(right['rows'],phase)
    assert [r for r in left['rows'] if r['phase']=='final_port'] == [r for r in right['rows'] if r['phase']=='final_port']
    for name in ('final.pb','final.bank','final.builder'):
        assert same_bytes(left['directory']/name,right['directory']/name), ('complete artifact bytes differ',name)
    rosters = {w:frames(arm['directory']/'final.bank',arm['directory']) for w,arm in arms.items()}
    for key in ('header','partitions','members','frame_metadata'):
        assert rosters[1][key] == rosters[4][key], ('BANK framing differs',key)
    assert len(rosters[1]['roster']) == len(rosters[4]['roster'])
    for a,b in zip(rosters[1]['roster'],rosters[4]['roster']):
        assert same_bytes(a['path'],b['path']), 'ordered complete source endpoint bytes differ'
    unique = []
    for w,arm in arms.items():
        payloads = [arm['directory']/'final.pb']+[Path(p['path']) for p in rosters[w]['roster']]
        for payload in payloads:
            alias = next((row for row in unique if same_bytes(row['path'],payload)),None)
            if alias is not None:
                alias['aliases'].append(str(payload)); continue
            row = digest(payload); row['aliases']=[str(payload)]
            row['commands'] = dict(original_observations_and_independent_whole_sankoff=list(map(str,[sys.executable,'-I','-B',VERIFIER,OBSERVATIONS,payload])))
            row['expected_verifier_status']='PASS_EXACT_DOMAIN_AND_INDEPENDENT_WHOLE_SCORES'
            unique.append(row)
    for row in unique:
        row['native_final_expected'] = dict(total=left['trajectory']['score'],ua=left['trajectory']['ua_score']) if any(Path(a).name=='final.pb' for a in row['aliases']) else None
    assert all(digest(row['path']) == row for row in pins), 'pinned acquisition/current closure input changed'
    write(root/'verification-plan.json',dict(status='PENDING_ROOT_BOTH_FRESH_SCIENTIFIC_VERIFIERS',payloads=unique,
        requirements='Execute every command serially under actual current closure. Require BOTH original observation and independent complete weighted Sankoff verdicts; match native_final_expected only where present. Preserve every failure; no historical PASS promotion.',
        geometry=dict(names=597,sites=29903,classes=1110,full_leaf_site_masks_compared=17852091),
        alias_policy='Only physical full-byte equality in this acquisition deduplicates. Every full source roster payload is included.'))
    costs = {}
    for w,arm in arms.items():
        e=arm['execution']; rows=arm['rows']; loci=arm['loci']
        costs[str(w)] = dict(child= json.loads((root/f'workers{w}.json').read_text()),
            native_end_to_end_ns=one(rows,'workspace_destroyed')['native_end_to_end_ns'],pair_preparation_ns=one(rows,'pair_preparation_wall')['elapsed_ns'],
            trajectory_call_ns=arm['trajectory']['total_ns'],context_WORK=sum(p['context_work'] for p in loci),
            local_preparation_WORK=sum(p['preparation_work'] for p in loci),search_WORK=sum(p['search_work'] for p in loci),trajectory_WORK=arm['trajectory']['work'],
            checkpoint_rows=[r for r in rows if r['phase'] in ('bank_checkpoint','builder_checkpoint','owned_checkpoint_after_domain_retirement')],
            budgets=arm['budgets'],execution=e,main=one(rows,'workspace_destroyed'),
            additional_scratch_peak=max(x['scratch_peak_bytes'] for x in e),reused_runtime_control_bytes=max(x['runtime_control_bytes'] for x in e),
            reused_runtime_stack_included_bytes=max(x['runtime_stack_bytes'] for x in e),
            note='Per-locus runtime roots/stack are reused; maxima, never sums. Control current is the copied pre-pool-destruction snapshot, not a live post-return provider query. Other temporary roles remain zero. MAIN destruction proves MAIN only; separate current lifecycle tests cover real local pool-provider release. Preparation/search WORK is logical cost, not isolated wall time. Role scratch peaks include documented serial overlap; RSS is cumulative and nonadditive.')
    write(root/'acquisition-result.json',dict(status='ACQUISITION_PASS_PENDING_BOTH_FRESH_SCIENTIFIC_VERIFIERS',scientific_qualification=False,
        complete_bounded_prefix=True,stop='locus_limit',global_search_complete=False,exact_full_artifact_and_published_roster_endpoint_RNG=True,
        trajectory={str(w):arm['trajectory'] for w,arm in arms.items()},rosters=rosters,costs=costs,
        host_preparation_seconds=prep_seconds,host_total_seconds=time.monotonic()-host_started,
        verification_plan=str(root/'verification-plan.json'),closure_note=digest(args.closure_note),
        scope='Same bounded automatic protected trajectory at workers1/4. No fixed score/gain, timing win, overlap peak, global plateau, STARTMAT or parity claim.'))

if __name__ == '__main__':
    main()
