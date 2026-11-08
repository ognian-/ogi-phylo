#!/usr/bin/env python3
"""Root-only App364 full-pattern matched acquisition; author does not execute.

Run after independent review, installation, local commit and native drainage.
This writes a fresh BOTH-gates plan for every distinct full current PB payload.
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
FROZEN = (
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
ARMS = (('optimized-w1', 1, True), ('optimized-w4', 4, True), ('fullclass-w1', 1, False))
TOP_PHASES = 'seed_work index_work selector_work locus_work final_work publication_work'.split()
ROUND_PHASES = 'context_work preparation_work search_work bank_work builder_work mapping_work rebase_work refresh_work verification_work'.split()
TRAJECTORY_EQUAL = '''outcome stop loci_attempted loci_committed loci_completed loci_published moves_scored
    donors_staged donors_published adoptions_staged adoptions_published seed_reuses context_reuses index_rebuilds
    score ua_score initial_rng_state attempted_rng_state private_rng_state next_rng_state published domains_committed
    requested_prefix_completed no_eligible cancelled seed_verified final_verified locus_limit_stop global_search_complete'''.split()
LOCUS_COSTS = set('work index_work round_work'.split()+ROUND_PHASES)
MIB = 1 << 20


def digest(path):
    path = Path(path).resolve(strict=True)
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(MIB), b''):
            h.update(chunk)
    return dict(path=str(path), bytes=path.stat().st_size, sha256=h.hexdigest())


def write(path, value):
    with Path(path).open('x') as stream:
        if isinstance(value, str):
            stream.write(value)
        else:
            json.dump(value, stream, indent=2); stream.write('\n')


def same_bytes(a, b):
    if Path(a).stat().st_size != Path(b).stat().st_size:
        return False
    with Path(a).open('rb') as left, Path(b).open('rb') as right:
        while True:
            x, y = left.read(MIB), right.read(MIB)
            if x != y:
                return False
            if not x:
                return True


def child_limits():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_AS, (16 << 30, 16 << 30))


def one(rows, phase):
    selected = [r for r in rows if r['phase'] == phase]
    assert len(selected) == 1, (phase, len(selected))
    return selected[0]


def run(directory, label, argv):
    """Reviewed predecessor process control; serial, raw failure output retained."""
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
    status = dict(argv=list(map(str, argv)), exit_code=process.returncode,
        termination='normal' if caught is None else type(caught).__name__, wall_seconds=time.monotonic()-started,
        child_user_seconds=after.ru_utime-before.ru_utime, child_system_seconds=after.ru_stime-before.ru_stime,
        child_peak_rss_kib=after.ru_maxrss,
        peak_scope='Cumulative child high-water since runner start; nonadditive, no per-phase RSS claim.',
        stdout=digest(stdout), stderr=digest(stderr), stderr_empty=not err)
    write(directory/(label+'.json'), status)
    if caught is not None:
        raise caught
    # Controlled clipped/nonzero arms remain data. Capture all three before
    # completeness rejection and before comparing any published endpoints.
    rows = [json.loads(line) for line in out.decode().splitlines() if line.startswith('{')]
    return rows, status


def frames(path, destination):
    """Held independent BANK format2 framing, copied inertly from C330 utility."""
    assert Path(path).stat().st_size <= 1 << 30
    data = Path(path).read_bytes(); at = 0
    def raw(size):
        nonlocal at
        assert 0 <= size <= len(data)-at
        value = data[at:at+size]; at += size; return value
    def word():
        return struct.unpack('<Q', raw(8))[0]
    assert raw(8) == b'L3PBANK\0'
    header = tuple(word() for _ in range(17))
    assert header[0:2] == (2, 1) and header[3] <= 64
    mode, count, total = word(), word(), word()
    assert mode == 1 and 1 <= count <= 65 and 1 <= total <= 100000
    partitions = tuple(tuple(word() for _ in range(6)) for _ in range(count))
    members = []
    for _ in range(3):
        count = word(); assert 1 <= count <= header[10]
        members.append(tuple(raw(word()).hex() for _ in range(count)))
    roster, metadata = [], []
    for ordinal in range(header[3]+1):
        actual, normalization, objective, size = word(), word(), word(), word()
        assert actual == ordinal and normalization in (0, 1, 2) and objective == 1
        metadata.append((actual, normalization, objective, size))
        target = destination/f'bank-frame-{ordinal}.pb'
        with target.open('xb') as stream:
            stream.write(raw(size))
        roster.append(digest(target))
    assert raw(8) == b'L3PBEND\0' and at == len(data)
    return dict(header=header, partitions=partitions, members=members, frame_metadata=metadata, roster=roster)


def check_arm(arm):
    rows, workers, factor = arm['rows'], arm['workers'], arm['factor']
    status = arm['child']
    assert status['exit_code'] == 0 and status['stderr_empty'], ('native arm did not complete', arm['label'], status)
    assert rows[-1]['phase'] == 'workspace_destroyed'
    main = one(rows, 'workspace_destroyed')
    assert main['main_current_bytes'] == main['result'] == 0
    policy = one(rows, 'policy')
    assert policy['factor_invariant_patterns'] == factor and policy['workers'] == workers
    expected_policy = dict(configured_tile=64, seed=19, starts=2, max_loci=2, max_sweeps=3,
        perturbations=1, max_nodes=23, max_moves=512, max_trials=512, max_keys=32, max_donors=2,
        max_work=WORK, main_limit_bytes=512*MIB, aggregate_limit_bytes=2<<30, role_limit_bytes=64*MIB, max_classes=1000000)
    assert all(policy[k] == v for k, v in expected_policy.items()), ('matched policy differs', policy)
    t = one(rows, 'trajectory')
    call = one(rows, 'trajectory_call')
    assert not call['unavailable'] and call['matches_report'] and call['call_outcome'] == t['outcome'], ('trajectory API outcome unavailable or differs from report', arm['label'], call)
    assert t['published'] == t['domains_committed'] == t['requested_prefix_completed'] == 1
    assert t['seed_verified'] == t['final_verified'] == t['locus_limit_stop'] == 1
    assert not t['global_search_complete'] and not t['cancelled']
    assert all(t[k] == 2 for k in ('loci_attempted','loci_committed','loci_completed','loci_published'))
    assert t['work'] == sum(t[k] for k in TOP_PHASES) <= t['max_work'] == WORK
    assert 0 < t['moves_scored'] <= 512 and t['donors_staged'] <= 2 and t['donors_published'] <= 2
    restore = one(rows, 'builder_restore')
    assert all(restore[k] for k in ('integrity_checked','snapshot_matched','restored'))
    checkpoint = one(rows, 'owned_checkpoint_after_domain_retirement')
    assert checkpoint['verified'] and checkpoint['classes'] == 1110
    assert (checkpoint['total'],checkpoint['ua']) == (checkpoint['reload_total'],checkpoint['reload_ua']) == (t['score'],t['ua_score'])
    assert all(one(rows, 'published_handles_retired')[k] for k in ('bank','builder','output'))
    loci = [r for r in rows if r['phase'] == 'selected_locus']
    patterns = [r for r in rows if r['phase'] == 'locus_patterns']
    executions = [r for r in rows if r['phase'] == 'locus_execution']
    assert len(loci) == len(patterns) == len(executions) == 2
    assert [r['ordinal'] for r in loci] == [0,1]
    assert sum(r['moves'] for r in loci) == t['moves_scored']
    assert sum(r['donors'] for r in loci) == t['donors_staged']
    phase_rows = []
    for locus, p, e in zip(loci, patterns, executions):
        assert e['ordinal'] == p['ordinal'] == locus['ordinal']
        assert locus['attempted'] and locus['committed'] and locus['completed'] and locus['selection_prepared']
        assert 0 < locus['anchor_leaves'] < 597 and locus['starts_finished'] > 0
        assert locus['raw_eligible_loci'] == locus['eligible_loci']+locus['metadata_excluded_loci']
        assert 2*locus['raw_eligible_loci'] == locus['admitted_slots']+locus['metadata_excluded_slots']
        subtotal = sum(locus[k] for k in ROUND_PHASES)
        assert subtotal <= locus['round_work'] <= locus['work'] <= WORK
        phase_rows.append(dict(ordinal=locus['ordinal'], measured={k:locus[k] for k in ROUND_PHASES},
            round_control_remainder_WORK=locus['round_work']-subtotal,
            outside_round_remainder_WORK=locus['work']-locus['round_work'], work=locus['work'],
            note='Exact arithmetic partition; remainders are derived control scopes, not separately timed phases. index_work is a retained subset observation, never added twice.'))
        assert p['snapshot_scope'] == 'actual_preparation'
        assert p['prepared'] and not p['cancelled']
        assert p['classes'] == 1110 == p['active_classes']+p['invariant_classes']
        assert p['classification_work'] <= locus['preparation_work']
        assert 0 <= p['numeric_tile_classes'] <= min(64,p['active_classes'])
        assert not p['active_classes'] or p['numeric_tile_classes'] > 0
        if p['reused']:
            assert p['classification_work'] == p['mask_reads'] == p['copy_bytes'] == 0
        if factor:
            assert p['enabled'], 'selected small proper part did not enable requested factoring'
            if not p['reused']:
                assert p['classification_work'] > 0 and p['mask_reads'] > 0
        else:
            assert not p['enabled'] and p['active_classes'] == 1110 and p['invariant_classes'] == 0
            assert p['constant_total'] == p['classification_work'] == p['mask_reads'] == p['copy_bytes'] == p['capacity_bytes'] == 0
            assert 0 < p['numeric_tile_classes'] <= min(policy['configured_tile'],p['active_classes'])
        if workers == 1:
            assert all(v == 0 for k,v in e.items() if k not in ('phase','ordinal')), e
            continue
        assert e['workers_requested'] in (0,4)
        assert 0 <= e['workers_used'] <= 4 and 0 <= e['lanes_peak'] <= 4
        assert e['submitted'] == e['succeeded'] and e['failed'] == e['cancelled'] == 0
        assert e['serial_tail_tiles'] <= e['serial_tiles'] and e['joins'] == e['drains']
        assert e['runtime_stack_bytes'] <= e['runtime_control_bytes']
        assert sum(e[k] for k in ('planning_work','kernel_work','reduction_work')) <= locus['search_work']
        if e['prepared']:
            assert e['workers_requested'] == 4 and 1 <= e['workers_used'] <= 4 and 1 <= e['lanes_peak'] <= 4
        if e['submitted']:
            assert all(e[k] for k in ('attempted','prepared','completed','joined','drained'))
            assert e['parallel_tiles'] > 0 and e['joins'] >= e['parallel_tiles']
            assert 1 <= e['peak_active_jobs'] <= min(e['workers_used'],e['lanes_peak'])
        if p['active_classes'] == 0:
            assert e['submitted'] == e['parallel_tiles'] == e['kernel_work'] == e['reduction_work'] == 0
        # No submitted-job, runtime-allocation, CPU-overlap or timing-win gate.
    budgets = [r for r in rows if r['phase'] == 'trajectory_budget']
    assert {b['role'] for b in budgets} == {'index','context_owner','local_owner','scratch','control','query','output','bank_controller','domain'}
    assert len(budgets) == 9
    for b in budgets:
        assert 0 <= b['current_bytes'] <= b['peak_bytes'] <= b['limit_bytes']
        if b['role'] == 'control':
            assert b['current_bytes'] == max(e['runtime_control_bytes'] for e in executions), ('actual copied control snapshot differs',b)
        elif b['role'] in ('index','context_owner','local_owner','scratch','query'):
            assert b['current_bytes'] == 0, ('nonruntime temporary retained in copied report',b)
    arm.update(trajectory=t,loci=loci,patterns=patterns,execution=executions,budgets=budgets,phase_partitions=phase_rows)


def verify_plan(root, arms):
    unique, rosters = [], {}
    for label, arm in arms.items():
        directory = arm['directory']
        payloads = []
        if (directory/'final.pb').exists():
            payloads.append(directory/'final.pb')
        if (directory/'final.bank').exists():
            rosters[label] = frames(directory/'final.bank',directory)
            payloads += [Path(p['path']) for p in rosters[label]['roster']]
        trajectories = [r for r in arm['rows'] if r['phase'] == 'trajectory']
        for payload in payloads:
            alias = next((row for row in unique if same_bytes(row['path'],payload)),None)
            if alias is None:
                alias = digest(payload); alias.update(aliases=[],native_final_expectations=[])
                alias['commands'] = dict(original_observations_and_independent_whole_sankoff=
                    list(map(str,[sys.executable,'-I','-B',VERIFIER,OBSERVATIONS,payload])))
                alias['expected_verifier_status'] = 'PASS_EXACT_DOMAIN_AND_INDEPENDENT_WHOLE_SCORES'
                unique.append(alias)
            alias['aliases'].append(str(payload))
            if payload.name == 'final.pb' and len(trajectories) == 1:
                t = trajectories[0]
                alias['native_final_expectations'].append(dict(arm=label,path=str(payload),total=t['score'],ua=t['ua_score']))
    write(root/'verification-plan.json',dict(status='PENDING_ROOT_BOTH_FRESH_SCIENTIFIC_VERDICTS',payloads=unique,
        geometry=dict(names=597,sites=29903,classes=1110,full_leaf_site_masks_compared=17852091),
        requirements='Run every command serially under actual current closure. Require BOTH original observation identity and independent complete weighted Sankoff verdicts per distinct full payload. Match all native_final_expectations where present, including preserved clipped prefixes. No historical PASS promotion.',
        alias_policy='Deduplication only by actual full-byte equality within this current acquisition; final PB and every retained BANK roster PB from all three arms included.'))
    return rosters


def main():
    if not __debug__:
        raise RuntimeError('assertions must remain enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('adapter','ogi-phylo','verify-fitch','closure-note','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args = parser.parse_args()
    root = args.output; root.mkdir(parents=True,exist_ok=False)
    started = time.monotonic()
    for path,size,sha in FROZEN:
        actual = digest(path)
        assert (actual['bytes'],actual['sha256']) == (size,sha), ('frozen input/helper changed',actual)
    inputs = [args.adapter,args.ogi_phylo,args.verify_fitch,args.closure_note,Path(__file__),Path(sys.executable)]+[p for p,_,_ in FROZEN]
    pins = [digest(p) for p in sorted(set(inputs),key=str)]
    write(root/'input-pins.json',pins)
    metadata = json.loads((SMALL/'two-loci-input.json').read_text())
    assert (metadata['leaves'],metadata['sites'],metadata['classes']) == (597,29903,1110)
    text = 'APP364_PLAN 1 597 29903 1110 8 9 '+str(len(metadata['marked_ports']))+'\n'
    for port in metadata['marked_ports']:
        assert port['role'] in ('M','O') and 1 <= len(port['members']) <= 64
        assert all('\n' not in n and 0 < len(n.encode()) < 1023 for n in port['members'])
        text += port['role']+' '+str(len(port['members']))+'\n'+'\n'.join(port['members'])+'\n'
    plan = root/'plan.txt'; write(plan,text)
    commands = {label:list(map(str,[args.adapter,SMALL/'second.bank',SMALL/'second.builder',plan,root/label,w,int(f)])) for label,w,f in ARMS}
    write(root/'frozen-protocol.json',dict(status='FROZEN_BEFORE_NATIVE',order=[a[0] for a in ARMS],commands=commands,
        geometry=dict(leaves=597,sites=29903,classes=1110,band=[8,9]),
        limits=dict(seed=19,starts=2,max_loci=2,max_sweeps=3,perturbations=1,max_nodes=23,max_moves=512,max_trials=512,max_keys=32,max_donors=2,tile=64,WORK=WORK),
        require_complete_bounded_prefix=True,require_locus_limit=True,require_actual_submitted_jobs=False,
        exact_trajectory_fields=TRAJECTORY_EQUAL,locus_noncomparison_fields=sorted(LOCUS_COSTS),
        hidden_observations='No internal per-start keys/sweep endpoints or borrowed-pattern query rows are exposed by trajectory; they are not invented. Detailed tiny/query/lifetime coverage is separate.',
        native_closure_note=digest(args.closure_note),scientific_status='BOTH_FRESH_VERDICTS_PER_DISTINCT_FULL_CURRENT_PAYLOAD'))
    preparation_seconds = time.monotonic()-started
    arms = {}
    for label,workers,factor in ARMS:
        directory = root/label; directory.mkdir()
        rows,child = run(root,label,commands[label])
        arms[label] = dict(label=label,directory=directory,rows=rows,child=child,workers=workers,factor=factor)
    # Plan all extant full outputs before completeness rejection, so a clipped
    # arm's different published prefix is retained and receives fresh gates too.
    rosters = verify_plan(root,arms)
    write(root/'captured-arms.json',dict(status='ALL_THREE_ARMS_CAPTURED_NO_QUALIFICATION',
        arms={label:dict(child=a['child'],trajectory=[r for r in a['rows'] if r['phase']=='trajectory'],
            trajectory_call=[r for r in a['rows'] if r['phase']=='trajectory_call'],
            loci=[r for r in a['rows'] if r['phase']=='selected_locus'],patterns=[r for r in a['rows'] if r['phase']=='locus_patterns'],
            published_boundary=[r for r in a['rows'] if r['phase']=='published_boundary']) for label,a in arms.items()}))
    try:
        for arm in arms.values():
            check_arm(arm)
        reference = arms['optimized-w1']
        for label,other in arms.items():
            assert {k:reference['trajectory'][k] for k in TRAJECTORY_EQUAL} == {k:other['trajectory'][k] for k in TRAJECTORY_EQUAL}, ('complete trajectory differs',label)
            assert [{k:v for k,v in r.items() if k not in LOCUS_COSTS} for r in reference['loci']] == [{k:v for k,v in r.items() if k not in LOCUS_COSTS} for r in other['loci']], ('complete selected loci/endpoints/RNG differ',label)
            for phase in ('final_PLAN','published_boundary'):
                assert one(reference['rows'],phase) == one(other['rows'],phase), (phase,label)
            assert [r for r in reference['rows'] if r['phase']=='final_port'] == [r for r in other['rows'] if r['phase']=='final_port']
            for name in ('final.pb','final.bank','final.builder'):
                assert same_bytes(reference['directory']/name,other['directory']/name), ('complete artifact differs',label,name)
            for key in ('header','partitions','members','frame_metadata'):
                assert rosters['optimized-w1'][key] == rosters[label][key], ('complete BANK framing differs',label,key)
            assert len(rosters['optimized-w1']['roster']) == len(rosters[label]['roster'])
            for a,b in zip(rosters['optimized-w1']['roster'],rosters[label]['roster']):
                assert same_bytes(a['path'],b['path']), ('ordered retained full source differs',label)
        assert reference['patterns'] == arms['optimized-w4']['patterns'], 'same optimized preparation pattern snapshots differ'
        assert all(digest(p['path']) == p for p in pins), 'pinned acquisition/current closure input changed'
    except AssertionError as error:
        write(root/'validation-failure.json',dict(status='FAIL_NO_QUALIFICATION',failure=repr(error),
            instructions='Preserve all raw arms/artifacts and execute the fresh per-payload scientific plan where artifacts exist. Review the narrow cause; never hide clipping differences or promote this run.'))
        raise
    costs = {}
    for label,a in arms.items():
        e,loci,rows = a['execution'],a['loci'],a['rows']
        costs[label] = dict(child=a['child'],native_end_to_end_ns=one(rows,'workspace_destroyed')['native_end_to_end_ns'],
            pair_preparation_ns=one(rows,'pair_preparation_wall')['elapsed_ns'],trajectory_call_ns=a['trajectory']['total_ns'],
            trajectory_phase_WORK={k:a['trajectory'][k] for k in TOP_PHASES},trajectory_WORK=a['trajectory']['work'],
            locus_phase_partitions=a['phase_partitions'],preparation_patterns=a['patterns'],execution=e,budgets=a['budgets'],
            checkpoint_rows=[r for r in rows if r['phase'] in ('bank_checkpoint','builder_checkpoint','owned_checkpoint_after_domain_retirement')],
            additional_scratch_peak_bytes=max(x['scratch_peak_bytes'] for x in e),
            reused_runtime_control_bytes=max(x['runtime_control_bytes'] for x in e),
            reused_runtime_stack_included_bytes=max(x['runtime_stack_bytes'] for x in e),main=one(rows,'workspace_destroyed'),
            note='Per-locus reused pool/scratch observations are maxima, never allocation sums. Control CURRENT is copied before pool destruction and equals exact actual runtime maximum; MAIN0 proves MAIN only. Separate lifecycle tests cover real provider release. Preparation/search WORK is logical, not an isolated wall timer. RSS is cumulative/nonadditive; stack is included in runtime control. Actual preparation snapshots retain fresh costs; no synthetic borrowed rows are emitted.')
    write(root/'acquisition-result.json',dict(status='ACQUISITION_PASS_PENDING_BOTH_FRESH_SCIENTIFIC_VERDICTS',scientific_qualification=False,
        complete_bounded_prefix=True,stop='locus_limit',global_search_complete=False,
        exact_full_artifact_and_published_roster_endpoint_RNG=True,trajectory={k:a['trajectory'] for k,a in arms.items()},
        rosters=rosters,costs=costs,host_preparation_seconds=preparation_seconds,host_total_seconds=time.monotonic()-started,
        verification_plan=str(root/'verification-plan.json'),closure_note=digest(args.closure_note),
        scope='Matched full1110-pattern optimized workers1/4 and explicit-false full-class worker1; no fixed output score/gain/timing/overlap/jobs, global convergence, biological win, STARTMAT/fullRS/parity claim.'))


if __name__ == '__main__':
    main()
