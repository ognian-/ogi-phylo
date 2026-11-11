#!/usr/bin/env python3
"""Root-only one current-language native query, fresh restore and literal CONTROL.

No host optimizer or objective scorer. Completed pinned ORIGINAL helpers decode
structure and actually execute the original-mask and separate four-state audits.
"""
import argparse
import hashlib
import importlib.machinery
import importlib.util
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
W_LIMIT, P_LIMIT = 560000000000, 600000000000
W0, P0, RNG = 75509975725, 120248892155, 5232703935550177304
ACQUIRED, REFINED, TRIALS = 1802004, 162486, 12672320
ROLES = ('controller','domain','observations','context','local_owner','scratch','primary','alternate')
PHASES = ('search_work','transfer_work','identity_work','rebase_work','compile_work','inventory_work','verification_work','control_work')
REUSE = ('reuse_dependency_arcs','reuse_cached_operations','reuse_classes','reuse_capacity_bytes','reuse_charge_bytes',
         'reuse_dirty_operations','reuse_dirty_arcs','reuse_reads','reuse_writes','reuse_miss_tiles','reuse_committed_tiles')
REUSE_FLAGS = ('reuse_requested','reuse_ready','reuse_fallback','reuse_withdrawn')


def read(path): return json.loads(Path(path).read_text())
def write(path, value):
    with Path(path).open('x') as stream:
        json.dump(value, stream, indent=2); stream.write('\n')
def sha(path):
    digest = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''): digest.update(block)
    return digest.hexdigest()
def verify(item):
    path = Path(item['path']); assert sha(path) == item['sha256'], str(path)
    if 'bytes' in item: assert path.stat().st_size == item['bytes']
    return dict(path=str(path), bytes=path.stat().st_size, sha256=sha(path))
def definitions(item, name):
    verify(item)
    loader = importlib.machinery.SourceFileLoader(name, item['path'])
    spec = importlib.util.spec_from_loader(name, loader)
    module = importlib.util.module_from_spec(spec); loader.exec_module(module)
    return module  # Completed ORIGINAL definitions only; no old main runs.
def one(events, phase):
    found = [r for r in events if r['phase'] == phase]; assert len(found) == 1, (phase,len(found))
    return found[0]
def summary(events, label):
    return one([r for r in events if r.get('label') == label], 'summary')['cells']


def archive(path, old, legacy, prior373, grant, output=None):
    """Public archive-v3 framing, unchanged epoch and completed refinement-v1.

    No numerical cache/paused cursor is admitted. Refinement LAST words are
    rebound ONLY when their result revision is current, as the public v3
    contract requires. A query adoption can make the retained LAST historical.
    """
    data = Path(path).read_bytes(); stream = old.framed(data,b'L3LOCA3\0',b'L3LOCE3\0')
    stream.take(8); wire = stream.record(48)
    assert wire[:3] == (3,1,6) and wire[4:7] == (33039,29903,14966)
    lengths = wire[31:37]; assert all(lengths) and sum(lengths) == len(stream.data)-stream.at
    sections = [stream.take(n) for n in lengths]; stream.end()
    h = wire[:35]+wire[37:]
    assert h[3] in (0,1,2) and h[9] == W_LIMIT and h[11] == P_LIMIT
    assert W0 <= h[10] <= W_LIMIT and P0 <= h[12] <= P_LIMIT
    assert tuple(h[14:22]) == tuple(grant['role_caps']) and h[25] == h[19]
    assert all(h[13:27]) and 0 < h[13] <= P_LIMIT and h[27] in (0,1)
    assert 0 < h[28] <= 100000 and 0 < h[29] <= 200000 and 0 < h[30] <= 1<<30
    assert 0 < h[45] <= h[44] <= 1<<30
    language,raw,vh,metadata = legacy.values_payload(sections[2],old,W_LIMIT)
    ep = old.Words(sections[3]); eh = ep.record(37)
    assert eh[:2] == (2,33039) and eh[2:6] == h[9:13] and eh[6:8] == (19,RNG)
    assert eh[11:25] == (16,1,1,101,300,2,10,3,16,128,16,100000,358801,12672320)
    assert 1 <= eh[25] <= 64 and eh[26:30] == (1,60000000000,1000000,64) and eh[35:37] == (1,8)
    assert eh[30] == 1 and eh[31] <= 4800
    durable = [ep.record(11) for _ in range(eh[30])]
    assert all(r[9] in (0,1) and r[10] in (0,1) for r in durable)
    assert eh[8:11] == (sum(r[6] for r in durable),sum(r[7] for r in durable),sum(r[9] for r in durable))
    assert durable[0][4] == eh[6] and durable[-1][5] == RNG
    history = ep.record(eh[31]); members = ep.record(eh[32]); changed = ep.record(eh[33])
    keys = [old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34])]
    roles = ep.record(eh[34]); ep.end(); assert not any(roles)
    initial_keys = [(k,'M') for k in keys]
    assert len(initial_keys) == 79 and [p[0] for p in language['ports']] == initial_keys
    selected = tuple(old.exact_members(old.slice_range(history,r[:2])) for r in durable)
    changed_members = tuple(tuple(keys[i] for i in old.slice_range(changed,r[2:4])) for r in durable)
    qp = old.Words(sections[4]); query = qp.record(37); qp.end(); assert query[0] == 1
    result = dict(version=3,wire_header=wire,header=h,sections=sections,whole=sections[0],identity=sections[1],
                  language=language,raw=raw,value_header=vh,metadata=metadata,epoch=eh,durable_rows=durable,
                  epoch_tail=sections[3][37*8:],selected=selected,changed_members=changed_members,query_cells=query)
    # These immutable public lineage facts identify the original successful
    # Science373 fork, never a new fork/refill or a numerical scoring receipt.
    lineage_parent = dict(archive_bytes=20806092,archive_checksum64=8919793680537413719)
    result['refinement'] = prior373.refinement(sections[5],result,old,ACQUIRED,lineage_parent)
    assert result['refinement']['summary']['candidates_scored'] == REFINED
    assert result['refinement']['header'][2]+REFINED == ACQUIRED+REFINED <= TRIALS
    if output is not None:
        with Path(output).open('xb') as target: target.write(sections[0])
    return result


def minima(previous, current):
    assert current['header'][3] == previous['header'][3]
    assert all(a <= b for a,b in zip(current['header'][13:31],previous['header'][13:31]))
    assert current['header'][44] <= previous['header'][44] and current['header'][45] <= previous['header'][45]


def preserved(initial, previous, current, old, adopted=False, restore_only=False):
    for key in ('identity','metadata','durable_rows','selected','changed_members','epoch_tail'):
        assert current[key] == previous[key], ('query/restore changed acquisition or identity',key)
    assert current['epoch'][:2] == previous['epoch'][:2] and current['epoch'][6:] == previous['epoch'][6:]
    assert current['epoch'][2] == previous['epoch'][2] == W_LIMIT
    assert current['epoch'][4] == previous['epoch'][4] == P_LIMIT
    assert current['sections'][5] == previous['sections'][5], 'query changed literal refinement/trial history'
    minima(previous,current)
    old.ordered_survivors(initial['language'],previous['language'],current['language'],adopted)
    # All79 are mandatory, so every actual semantic context must survive.
    # This compares full annotations/member/geometry tuples, not entry counts.
    assert old.contexts(previous['language']) <= old.contexts(current['language'])
    if not adopted:
        for key in ('whole','language','raw','value_header'):
            assert current[key] == previous[key], ('nonadopting query changed current basis',key)
        assert current['header'][7:9] == previous['header'][7:9]
    if restore_only:
        assert current['query_cells'] == previous['query_cells'] and current['header'][10] == previous['header'][10]


def validate_query(events, prepared, current, base, closed, old, grant):
    call, search = one(events,'query'),one(events,'search'); q = current['query_cells']
    closed.query_record(current)
    # Native controller prework may narrow the saved per-search WORK policy.
    # The archived positive ceiling is bounded by the request, never equal by
    # assumption. All actual phase/debit/history checks below remain intact.
    assert q[1] and 0 < q[2] <= grant['call_work']
    assert q[3:10] == (14966,64,64,64,100000,grant['max_prefixes'],64)
    assert q[10:15] == (1,int(bool(call['finished'])),int(not call['finished']),int(bool(call['adopted'])),call['work'])
    assert q[15:22] == (1,prepared['value_header'][1],current['value_header'][1],1,prepared['header'][10],current['header'][10],call['work'])
    assert q[22:26] == prepared['header'][7:9]+current['header'][7:9]
    assert q[29] == call['outcome'] and q[30] == search['stop']
    assert q[33] == search['completed'] and q[34] == search['optimal'] and q[35] == call['adopted'] and q[36] == call['cancelled']
    assert q[32] == search['selected_derivation_available']
    if q[32]: assert q[28] == search['selected_derivation']
    if q[31]: assert q[26] == search['upper_bound'] and q[27] <= q[26]
    assert not search['optimal'] or search['completed']
    assert summary(events,'returned') == summary(events,'inspect') == list(q[10:])
    assert summary(events,'before') == list(prepared['query_cells'][10:])
    gain = current['header'][7] < prepared['header'][7]
    assert gain == bool(call['adopted']) and call['published'] == call['adopted']
    if gain: assert q[31] and q[24:26] == q[26:28]
    before = {r['role']:r for r in events if r['phase'] == 'budget_before_query'}
    after = {r['role']:r for r in events if r['phase'] == 'budget_after_query'}
    assert set(before) == set(after) == set(ROLES)
    compact = one(events,'compact'); base.validate_compact(compact,call,after,14966)
    assert all(isinstance(compact[k],int) and 0 <= compact[k] < 1<<64 for k in REUSE)
    assert all(compact[k] in (0,1) for k in REUSE_FLAGS)
    if compact['reuse_ready']: assert compact['reuse_requested']
    assert compact['reuse_capacity_bytes'] <= compact['reuse_charge_bytes']
    # Failure/withdrawal diagnostics remain actual observations; no required
    # hit/dirty/read/write count or performance benefit is manufactured.
    pruning = one(events,'pruning')
    assert all(isinstance(v,int) and 0 <= v < 1<<64 for k,v in pruning.items() if k != 'phase')
    assert all(pruning[k] in (0,1) for k in ('requested','baseline_ready','fallback','last_valid','last_exact','last_sufficient'))
    secondary = one(events,'secondary')
    assert secondary['current'] == 0 and secondary['limit'] == min(after[k]['limit'] for k in ('context','primary','alternate'))
    assert secondary['scratch_peak'] <= secondary['peak'] <= secondary['limit']
    assert sum(after[k]['copy_bytes']-before[k]['copy_bytes'] for k in ROLES)+secondary['copy_bytes'] == call['copy_bytes']
    assert not after['scratch']['current'] and not after['context']['current']
    scores = {r['label']:r for r in events if r['phase'] == 'score'}
    assert set(scores) == {'source','winner','round','final'}
    assert sum(scores[k]['work'] for k in ('source','round','final')) <= call['verification_work']
    assert scores['winner']['work'] <= call['transfer_work']
    if scores['source']['completed']: assert (scores['source']['TOTAL'],scores['source']['UA']) == prepared['header'][7:9]
    for key in ('round','final'):
        if scores[key]['completed']: assert (scores[key]['TOTAL'],scores[key]['UA']) == current['header'][7:9]
    if gain:
        assert all(r['completed'] for r in scores.values())
        assert (scores['winner']['TOTAL'],scores['winner']['UA']) == current['header'][7:9]
    last = one(events,'last_bound')
    assert all(last[k] in (0,1) for k in ('present','bound_exact','first_available','words_available'))
    return dict(call=call,search=search,compact=compact,pruning=pruning,last_bound=last,gain=gain)


def ledger(events, previous, grant, querying, expected_final_refusal=False):
    w,p = previous['header'][10],previous['header'][12]; calls = []
    for r in events:
        phase = r['phase']
        if phase == 'restore':
            assert r['completed'] and r['restored'] and r['extra_P'] == r['work'] and not r['cancelled']
            p += r['work']; assert (r['W'],r['P']) == (w,p)
        elif phase == 'checkpoint':
            assert r['completed'] and r['published'] and not r['cancelled'] and r['source_fresh'] and r['reload_fresh']
            assert r['source_work']+r['reload_work'] <= r['work']
            assert (r['source_TOTAL'],r['source_UA']) == (r['reload_TOTAL'],r['reload_UA'])
            p += r['work']; assert (r['W'],r['P']) == (w,p)
        elif phase == 'query':
            calls.append(r); assert querying and len(calls) == 1 and (r['before_W'],r['before_P']) == (w,p)
            assert r['attempted'] and r['retained'] and not r['cancelled'] and not r['stale']
            assert r['error'] in (0,4) and 0 < r['work'] <= grant['call_work'] <= min(60000000000,W_LIMIT-w)
            assert r['requested_work'] == grant['call_work'] and r['requested_prefixes'] == grant['max_prefixes']
            assert sum(r[k] for k in PHASES) == r['work']
            w += r['work']; assert (r['W'],r['P']) == (w,p)
        elif phase == 'state':
            assert (r['W'],r['P']) == (w,p) and r['W_limit'] == W_LIMIT and r['P_limit'] == P_LIMIT
            assert r['ready'] and r['retained'] and r['loci'] == 1 and r['RNG'] == RNG
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert r['limit'] == grant['role_caps'][ROLES.index(r['role'])]
            assert 0 <= r['scratch'] <= r['current'] <= r['peak'] <= r['limit'] and r['scratch_peak'] <= r['peak']
            if phase == 'destroyed_budget': assert not r['current']
        elif phase == 'provider': assert not r['current']
        elif phase == 'source_policy': assert not r['source_score_reused']
    assert bool(calls) == querying and w <= W_LIMIT and p <= P_LIMIT
    destroyed = one(events,'destroyed'); assert destroyed['providers_zero']
    if expected_final_refusal:
        assert querying and destroyed['result'] == 1
        assert not any(r['phase'] in ('retirement','phase_complete') for r in events)
        assert not any(r['phase'] == 'summary' and r['label'] == 'final' for r in events)
        assert [r['label'] for r in events if r['phase'] == 'state'][-1] == 'boundary-001'
    else:
        retired,done = one(events,'retirement'),one(events,'phase_complete')
        assert retired['owner_reset'] and retired['owned_usable'] and retired['owned_nodes'] > 0
        assert (retired['owned_leaves'],retired['owned_sites'],retired['owned_classes']) == (33039,29903,14966)
        assert not retired['extra_score_calls']
        assert done['query_calls'] == len(calls) and done['restore_only'] == (not querying) and done['usable']
        assert not done['acquisition_calls'] and not done['refinement_calls'] and not done['fork_calls']
        assert not destroyed['result']
    return dict(W=w,P=p,new_W=w-previous['header'][10],new_P=p-previous['header'][12],query_calls=len(calls),
                interrupted_final_refusal=expected_final_refusal,native_exit_success=not expected_final_refusal)


def measured_call(base, old, held, legacy, prior373, closed, args, grant, initial, previous, mode, source, directory, forward, remaining,
                  refuse_final=False):
    assert not refuse_final or mode == 'query'
    started = time.monotonic(); source_pin = held.pin(source); checker = os.fork()
    if checker == 0:
        def interrupt(signum, frame): raise RuntimeError('native stopped before independent boundary gate')
        signal.signal(signal.SIGTERM,interrupt); status,label = 1,'prepared'
        try:
            while not (directory/'prepared.ready').exists(): remaining(); time.sleep(.1)
            events = legacy.prefix_rows(directory/'native.stdout')
            prepared = archive(directory/'prepared.local',old,legacy,prior373,grant,directory/'prepared.pb')
            preserved(initial,previous,prepared,old,restore_only=True)
            base.bind_whole(prepared,old,held); domain = base.metadata(events,held)
            if forward: assert held.same_bytes(directory/'prepared.local',forward/'prepared.local')
            write(directory/'prepared-gate.json',dict(status='OWNED_CURRENT162_OR_RESTORED_QUERY_BOUNDARY_BOUND',
                inventory=base.inventory(prepared),joint_actual_trials=ACQUIRED+REFINED,query_history=prepared['query_cells'],
                complete_semantic_survivors=True,no_new_acquisition_refinement_or_domain=True))
            remaining(); (directory/'allow-prepared').touch(exist_ok=False)
            label = 'boundary-001'
            while not (directory/(label+'.ready')).exists(): remaining(); time.sleep(.1)
            events = legacy.prefix_rows(directory/'native.stdout')
            current = archive(directory/'final.local',old,legacy,prior373,grant,directory/'boundary-001.pb')
            calls = [r for r in events if r['phase'] == 'query']; assert len(calls) == (mode == 'query')
            adopted = bool(calls and calls[0]['adopted'])
            preserved(initial,prepared,current,old,adopted,restore_only=(mode == 'restore'))
            checked = validate_query(events,prepared,current,base,closed,old,grant) if calls else None
            binding = base.bind_whole(current,old,held)
            native = [r for r in events if r['phase'] == 'checkpoint'][-1]
            assert (native['source_TOTAL'],native['source_UA']) == current['header'][7:9] == (native['reload_TOTAL'],native['reload_UA'])
            # Every published strict gain AND every final restore in EACH arm
            # receives new actually executed original-mask + four-state passes.
            qualification = old.qualify(held,directory/'boundary-001.pb',directory,
                'gain-full-domain' if adopted else 'final-full-domain',current['header'][7:9],domain,remaining,native) if adopted or mode == 'restore' else None
            if forward: assert held.same_bytes(directory/'final.local',forward/'final.local')
            write(directory/'boundary-001-gate.json',dict(status='NATIVE_QUERY_OR_FINAL_RESTORE_BOUNDARY_CHECKED',
                adopted=adopted,query=checked,binding=binding,qualification=qualification,
                refinement_LAST_current=bool(current['refinement']['last']['result_revision'] == current['value_header'][1]),
                current_refinement_endpoint_binding=current['refinement']['current_endpoint_binding']))
            write(directory/'checker-result.json',dict(status='PASS_EXPECTED_FINAL_REFUSAL' if refuse_final else 'PASS',
                adopted=adopted,query=checked,binding=binding,qualification=qualification,deliberate_final_refusal=refuse_final))
            # Persist the successful corrected validation before releasing the
            # native process into the intentional refusal/exit1 branch.
            remaining(); (directory/('refuse-boundary-001' if refuse_final else 'allow-boundary-001')).touch(exist_ok=False)
            status = 0
        except BaseException as exc:
            (directory/('refuse-'+label)).touch(exist_ok=False)
            write(directory/'checker-failure.json',dict(error=repr(exc),gate=label,no_retry=True))
        finally:
            write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started)); os._exit(status)
    failure = result = None
    try:
        result = held.run(directory,'native',[args.adapter,mode,source,directory,grant['call_work'],grant['max_prefixes'],*grant['role_caps']],remaining())
    except AssertionError as exc:
        if refuse_final:
            try:
                expected = read(directory/'native.measurement.json')
                assert expected['exit_code'] == 1 and not expected['hard_timeout'] and expected['process_group_drained']
                assert read(directory/'checker-result.json')['status'] == 'PASS_EXPECTED_FINAL_REFUSAL'
                assert (directory/'native.stderr').read_bytes() == b'phase=saved_final code=6 offset=0 message=host refused boundary\n'
                result = (legacy.rows(directory/'native.stdout'),expected)
            except BaseException:
                failure = exc
        else: failure = exc
    except BaseException as exc: failure = exc
    finally:
        if failure is not None:
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage = os.wait4(checker,0)
        write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,process_drained=True,
            scope='host structure gates plus actually executed original-mask and separate four-state checks'))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status) == 0 and held.pin(source) == source_pin
    return (*result,read(directory/'checker-result.json'))


def committed(expected):
    repo = Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip() == expected
    names = ('adapter374.cpp','run_science374.py','README.md','helper-pins.json','public-inputs.json','proposed-CMake.cmake')
    for name in names:
        path = HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()]) == path.read_bytes()
    return dict(commit=expected,files=[str(HERE/name) for name in names])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('root','adapter','grant','closed369','compile-record','link-record'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--originals-commit',required=True)
    args = parser.parse_args(); started = time.monotonic()
    inputs,pins,grant = read(HERE/'public-inputs.json'),read(HERE/'helper-pins.json'),read(args.grant)
    assert not sys.flags.optimize and grant['authorized_by'] == 'Root' and grant['scope'] == 'CURRENT162_ONE_QUERY_RESTORE_LITERAL_CONTROL'
    root = args.root.resolve(); assert str(root) == grant['root'] and grant['originals_commit'] == args.originals_commit
    assert grant['exclusive_native_reservation'] and grant['native_builds_and_checkpoint_drained'] and grant['normal_extra_P'] == 0
    assert 0 < grant['window_seconds'] <= 7200 and 0 < grant['call_work'] <= 60000000000 and grant['max_prefixes'] == 512
    assert grant['W_limit'] == W_LIMIT and grant['P_limit'] == P_LIMIT and grant['joint_actual_trials'] == ACQUIRED+REFINED
    assert args.adapter.is_absolute() and str(args.adapter) == grant['frozen_adapter_path'] and sha(args.adapter) == grant['adapter_sha256']
    assert str(args.compile_record) == grant['compile_record']['path'] and str(args.link_record) == grant['link_record']['path']
    verify(grant['compile_record']); verify(grant['link_record'])  # Opaque compile/link pins; never inspect producer bodies.
    assert grant['source_first'] == inputs['source_first']; verify(grant['source_first'])
    assert len(grant['role_caps']) == 8 and all(0 < c <= 48<<30 for c in grant['role_caps'])
    assert sum(grant['role_caps'])+75*(1<<28) <= 48<<30
    assert sha(HERE/'public-inputs.json') == grant['public_inputs_sha256'] and sha(HERE/'helper-pins.json') == grant['helper_pins_sha256']
    support = [verify(p) for p in pins['completed_originals']+pins['public_contracts']]
    initial_pins = [verify(inputs[k]) for k in ('parent_archive','parent_pb','previous_qualified_result','accepted_historical_audit')]
    previous_result = read(inputs['previous_qualified_result']['path'])
    assert (previous_result['TOTAL'],previous_result['UA'],previous_result['W'],previous_result['P']) == (59882,2,W0,P0)
    assert previous_result['joint_actual_trials'] == ACQUIRED+REFINED
    audit = read(inputs['accepted_historical_audit']['path'])
    assert audit['status'] == 'ROOT_ACCEPTED_EXACT_HISTORICAL_COMPLETED_CANDIDATE_TRIALS' and audit['historical_actual_trials'] == ACQUIRED
    originals = committed(args.originals_commit)
    base = definitions(pins['science371_host'],'science374_closed371')
    legacy = definitions(pins['science372_host'],'science374_closed372')
    prior373 = definitions(pins['science373_host'],'science374_closed373')
    assert sha(args.closed369) == pins['closed369_sha256']
    closed,old,held = base.helpers(args.closed369)
    assert sha(held.MAT) == inputs['original_MAT']['sha256'] and sha(held.REF) == inputs['original_reference']['sha256']
    parent_path = Path(inputs['parent_archive']['path'])
    initial = archive(parent_path,old,legacy,prior373,grant)
    assert initial['whole'] == Path(inputs['parent_pb']['path']).read_bytes()
    assert initial['header'][7:13] == (59882,2,W_LIMIT,W0,P_LIMIT,P0)
    assert initial['value_header'][1] == 5 and initial['header'][35] == 162 and initial['query_cells'] == (1,)+(0,)*36
    assert initial['refinement']['last']['result_revision'] == 5
    root.mkdir(parents=True,exist_ok=False)
    source_pins = initial_pins+support+[verify(pins[k]) for k in ('science371_host','science372_host','science373_host')]+[verify(inputs['source_first'])]
    source_pins += [held.pin(p) for p in (args.grant,args.adapter,args.compile_record,args.link_record,args.closed369,HERE/'public-inputs.json',HERE/'helper-pins.json')]
    write(root/'admission.json',dict(grant=grant,originals=originals,pins=source_pins,initial_language=base.inventory(initial),
        joint_actual_trials=ACQUIRED+REFINED,no_new_fork_refill_reset_acquisition_refinement_or_domain=True,
        historical_counter_audit_physical_cost_separate=True,campaign_credit=False))
    def remaining():
        result = grant['window_seconds']-(time.monotonic()-started)
        assert result > 0,'shared forward/restore/CONTROL/independent-qualifier deadline expired'
        return result
    forwards,qualifications,results = {},[],{}
    for side in ('science1','science2'):
        previous,source = initial,parent_path
        for mode in ('query','restore'):
            directory = root/side/mode; directory.mkdir(parents=True,exist_ok=False)
            try:
                events,measurement,checked = measured_call(base,old,held,legacy,prior373,closed,args,grant,initial,previous,mode,source,directory,
                    forwards.get(mode) if side == 'science2' else None,remaining)
                actual = ledger(events,previous,grant,mode == 'query')
                current = archive(directory/'final.local',old,legacy,prior373,grant,directory/'final.pb')
                assert (actual['W'],actual['P']) == (current['header'][10],current['header'][12])
                assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb')
                assert (one(events,'retirement')['TOTAL'],one(events,'retirement')['UA']) == current['header'][7:9]
                assert summary(events,'final') == list(current['query_cells'][10:])
                if side == 'science1': forwards[mode] = directory
                else:
                    forward = forwards[mode]
                    assert events == legacy.rows(forward/'native.stdout')
                    for name in ('native.stdout','native.stderr','prepared.local','prepared.pb','final.local','final.pb','boundary-001.pb'):
                        assert held.same_bytes(directory/name,forward/name), ('literal CONTROL mismatch',mode,name)
                if checked['qualification']:
                    assert held.same_bytes(directory/'final.pb',checked['qualification']['payload']['path'])
                    qualifications.append(dict(arm=side,stage=mode,qualification=checked['qualification']))
                record = dict(status='CURRENT_NATIVE_QUERY_OR_FINAL_RESTORE_CHECKED',measurement=measurement,ledger=actual,checker=checked,
                    native_whole_method='Fitch',independent_whole_method='actually_executed_four_state_Sankoff' if checked['qualification'] else None,
                    current_language=base.inventory(current),complete_semantic_survivors=True,
                    current_refinement_LAST=bool(current['refinement']['last']['result_revision'] == current['value_header'][1]),
                    owned_final_after_retirement=held.pin(directory/'final.pb'),control_credit=0,campaign_credit=False)
                write(directory/'result.json',record); results[(side,mode)] = record
                previous,source = current,directory/'final.local'; remaining()
            except BaseException as exc:
                prefix = legacy.prefix_rows(directory/'native.stdout')
                write(directory/'failure.json',dict(status='STOP_PRESERVE_ACTUAL_PREFIX_NO_RETRY_REFILL',error=repr(exc),source=str(source),
                    reported_prefix=prefix,unknown_unreported_internal_prefix=not any(r.get('phase') == 'destroyed' for r in prefix),
                    existing_owned_checkpoints=[p.name for p in directory.glob('*.local')],raw_preserved=True,campaign_credit=False))
                raise
    assert all(held.pin(p['path']) == p for p in source_pins); remaining()
    final = archive(root/'science1/restore/final.local',old,legacy,prior373,grant)
    q = final['query_cells']; call = results[('science1','query')]['checker']['query']
    final_qualifications = [q_ for q_ in qualifications if q_['stage'] == 'restore']; assert len(final_qualifications) == 2
    costs = {side:dict(new_W=sum(results[(side,stage)]['ledger']['new_W'] for stage in ('query','restore')),
                       new_P=sum(results[(side,stage)]['ledger']['new_P'] for stage in ('query','restore')))
             for side in ('science1','science2')}
    assert all(v['new_W'] == final['header'][10]-W0 and v['new_P'] == final['header'][12]-P0 for v in costs.values())
    write(root/'result.json',dict(status='ONE_CURRENT162_QUERY_FRESH_RESTORE_AND_LITERAL_CONTROL_QUALIFIED',
        native_whole_method='Fitch',independent_whole_method='actually_executed_four_state_Sankoff',
        TOTAL=final['header'][7],UA=final['header'][8],target=59699,gap=max(0,final['header'][7]-59699),whole_gain=59882-final['header'][7],
        W=final['header'][10],P=final['header'][12],W_limit=W_LIMIT,P_limit=P_LIMIT,
        physical_new_W_per_arm=final['header'][10]-W0,physical_new_P_per_arm=final['header'][12]-P0,
        native_physical_costs_by_arm=costs,
        physical_new_W_both_arms=sum(v['new_W'] for v in costs.values()),physical_new_P_both_arms=sum(v['new_P'] for v in costs.values()),
        inherited_W_once=W0,inherited_P_once=P0,historical_counter_audit_physical_cost_separate=True,
        acquired_actual_trials=ACQUIRED,refined_actual_trials=REFINED,joint_actual_trials=ACQUIRED+REFINED,
        native_schedule=[['query','query'],['restore','restore']],scientific_query_calls=1,CONTROL_query_calls=1,
        query=call['call'],search=call['search'],compact=call['compact'],pruning=call['pruning'],last_bound=call['last_bound'],
        query_finished=bool(q[11]),query_failed=bool(q[12]),query_adopted=bool(q[35]),
        query_outcome_status=('retained_failed_query_prefix' if q[12] else
                              'finite_input_language_optimum_verified' if q[33] and q[34] else 'retained_incomplete_query'),
        input_language_search_completed=bool(q[33]),input_language_optimal=bool(q[34]),
        input_language_revision=q[16],result_revision=q[17],current_revision=final['value_header'][1],
        current_language_closed=bool(q[33] and q[34] and q[16] == final['value_header'][1]),
        initial_language=base.inventory(initial),current_language=base.inventory(final),complete_semantic_survivors=True,
        executed_qualifications=qualifications,actually_executed_independent_payload_qualifications=len(qualifications),
        final_qualifications_each_arm=final_qualifications,CONTROL_literal=True,CONTROL_discovery_credit=0,
        no_new_acquisition_refinement_or_domain=True,global_optimum_claim=False,forced_gain=False,timing_win_claim=False,
        elapsed_seconds=time.monotonic()-started,shared_window_seconds=grant['window_seconds'],campaign_credit=False))


if __name__ == '__main__': main()
