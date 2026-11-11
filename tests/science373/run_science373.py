#!/usr/bin/env python3
"""Root-only owned-parent fork, CURRENT/LAST refinement and literal CONTROL.

This host observes structure, schedules explicit calls and invokes completed
independent qualifiers. It contains no candidate search or objective scorer.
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
LIMIT, CHILD_W, ADD_W, TRIALS = 600000000000, 560000000000, 500000000000, 12672320
PARENT_W, PARENT_P, RNG = 54875951213, 67666195449, 5232703935550177304
ROLES = ('controller','domain','observations','context','local_owner','scratch','primary','alternate')
AGG = ('attempts','finished','failures','adoptions','work','nni_attempted','nni_completed',
       'spr_attempted','spr_completed','candidates_scored','accepted_steps','new_contexts','retired_ports','retired_contexts')
LAST = ('ordinal','input_revision','result_revision','part','before_work','after_work','work',
        'before_total','before_ua','seed_total','seed_ua','endpoint_total','endpoint_ua','after_total','after_ua',
        'nni_attempted','nni_completed','spr_attempted','spr_completed','candidates_scored','accepted_nni','accepted_spr','selected_endpoints',
        'new_contexts','retired_ports','retired_contexts','stop','outcome','error_code','seed_kind','seed_identity',
        'finished','adopted','cancelled','nni_plateau','spr_plateau','seed_ready','prefix_ready','prefix_completed',
        'member_count','choice_count','endpoint_choice_count','seed_key_words','endpoint_key_words')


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
    path = Path(item['path']); assert sha(path) == item['sha256']
    if 'bytes' in item: assert path.stat().st_size == item['bytes']
    return dict(path=str(path), bytes=path.stat().st_size, sha256=sha(path))
def definitions(item, name):
    verify(item)
    loader = importlib.machinery.SourceFileLoader(name, item['path'])
    spec = importlib.util.spec_from_loader(name, loader)
    module = importlib.util.module_from_spec(spec); loader.exec_module(module)
    return module  # Completed ORIGINAL definitions only; no main is called.
def one(events, phase):
    found = [r for r in events if r['phase'] == phase]; assert len(found) == 1, (phase,len(found))
    return found[0]
def tagged(events, phase, origin):
    found = [r for r in events if r['phase'] == phase and r['origin'] == origin]
    assert len(found) == 1, (phase,origin,len(found)); return found[0]


def binary_key(words, members):
    """Independent arity/unique-global-leaf reader of a complete ordered key."""
    assert len(words) == 2 * (2 * len(members) - 1)
    pending, leaves = 1, []
    for kind, value in zip(words[::2], words[1::2]):
        assert pending > 0
        pending -= 1
        if kind == 1: assert value == 0; pending += 2
        else: assert kind == 0 and 0 <= value < 33039; leaves.append(value)
    assert not pending and len(leaves) == len(set(leaves)) and tuple(sorted(leaves)) == members


def rebound_endpoint(snapshot, last, word, key, members):
    """Actual public annotation expansion; no selector flattening assumption."""
    language = snapshot['language']; ports = language['ports']
    keys = [row[0] for row in ports]
    roots = [i for i, row in enumerate(ports) if row[0][0] == members]
    assert len(roots) == 1
    consumed, seen = 0, set()
    def annotation(row):
        if row[0] == 'leaf': return row
        if row[0] == 'reference': return port(keys.index(row[1]))
        assert row[0] == 'binary'; return ('binary',annotation(row[1]),annotation(row[2]))
    def port(index):
        nonlocal consumed
        assert index not in seen and consumed < len(word)
        seen.add(index); p, partition, left, right = word[consumed]; consumed += 1
        assert p == index and partition < len(ports[p][3])
        sides = ports[p][3][partition][1]
        assert left < len(sides[0]) and right < len(sides[1])
        return ('binary',annotation(sides[0][left]),annotation(sides[1][right]))
    tree = port(roots[0]); assert consumed == len(word)
    emitted, todo = [], [tree]
    while todo:
        node = todo.pop()
        if node[0] == 'leaf': emitted.extend((0,node[1]))
        else: assert node[0] == 'binary'; emitted.extend((1,0)); todo.extend((node[2],node[1]))
    assert tuple(emitted) == key
    binary_key(tuple(emitted), members)
    return dict(current_part=roots[0], reached_ports=len(seen), global_members=len(members),
                ordered_endpoint_key_sha256=hashlib.sha256(json.dumps(emitted,separators=(',',':')).encode()).hexdigest())


def refinement(data, snapshot, old, inherited, parent):
    stream = old.Words(data); h = stream.record(84)
    assert h[0] == 1 and h[1] == 1 and h[2] == inherited and h[3] == 1
    lineage, policy = h[4:18], h[19:26]
    assert lineage[:2] == (parent['archive_bytes'], parent['archive_checksum64'])
    assert lineage[2:12] == (60000000000,PARENT_W,LIMIT,PARENT_P,4,RNG,1,161,0,ADD_W)
    assert 18 <= lineage[12] <= LIMIT-PARENT_P and lineage[13] == inherited
    assert h[18] in (0,1)
    if h[18]:
        assert 0 < policy[0] <= 60000000000 and policy[1:3] == (1000000,64)
        assert 1 <= policy[3] <= 64 and policy[4] <= 3 and 1 <= policy[5] <= TRIALS and policy[6] == 2
    else: assert policy == (0,)*7
    summary, last = dict(zip(AGG,h[26:40])), dict(zip(LAST,h[40:84]))
    assert summary['finished']+summary['failures'] == summary['attempts']
    assert summary['adoptions'] <= summary['finished'] and inherited+summary['candidates_scored'] <= TRIALS
    assert summary['nni_completed'] <= summary['nni_attempted'] and summary['spr_completed'] <= summary['spr_attempted']
    assert summary['accepted_steps'] <= summary['nni_completed']+summary['spr_completed']
    assert summary['work'] >= 58*summary['attempts']
    members = stream.record(last['member_count'])
    seed = tuple(stream.record(4) for _ in range(last['choice_count']))
    endpoint = tuple(stream.record(4) for _ in range(last['endpoint_choice_count']))
    seed_key, endpoint_key = stream.record(last['seed_key_words']), stream.record(last['endpoint_key_words'])
    stream.end()
    assert all(last[k] in (0,1) for k in LAST[31:39])
    assert last['outcome'] <= 2 and last['stop'] <= 10 and last['error_code'] <= 6 and last['seed_kind'] <= 3
    for word in (seed,endpoint):
        assert len({v[0] for v in word}) == len(word) <= len(snapshot['language']['ports'])
        assert all(p < len(snapshot['language']['ports']) and q < 100000 and a < 64 and b < 64 for p,q,a,b in word)
    binding = None
    if not summary['attempts']:
        assert h[26:] == (0,)*58 and not (members or seed or endpoint or seed_key or endpoint_key)
    else:
        assert last['ordinal'] == summary['attempts'] and last['before_work']+last['work'] == last['after_work'] <= snapshot['header'][10]
        assert 58 <= last['work'] <= policy[0] and summary['work'] <= last['after_work']
        assert last['nni_attempted']+last['spr_attempted'] <= 64 and last['spr_attempted'] <= 3
        for prefix in ('nni','spr'): assert last[prefix+'_completed'] <= last[prefix+'_attempted'] <= summary[prefix+'_attempted']
        assert last['candidates_scored'] <= summary['candidates_scored']
        for total, ua in (('before_total','before_ua'),('seed_total','seed_ua'),('endpoint_total','endpoint_ua'),('after_total','after_ua')):
            assert last[ua] <= last[total]
        if last['seed_ready']:
            assert 101 <= len(members) <= 300 and members == old.exact_members(members) and seed
            binary_key(seed_key,members)
        else: assert not (members or seed or endpoint or seed_key or endpoint_key)
        if last['prefix_ready']: binary_key(endpoint_key,members)
        else: assert not endpoint_key
        if last['finished']:
            assert last['seed_ready'] and last['prefix_ready'] and endpoint and not last['cancelled'] and not last['error_code']
            assert 1 <= last['selected_endpoints'] <= 2
            if last['outcome'] == 1: assert last['stop'] in (1,2,3)
            else: assert last['outcome'] == 2 and last['stop'] in (4,5,6,7,8)
        else: assert not endpoint and not last['adopted']
        if last['adopted']:
            assert last['finished'] and last['after_total'] == last['endpoint_total'] < last['before_total']
            assert last['result_revision'] > last['input_revision']
        else: assert last['after_total'] == last['before_total']
        if last['result_revision'] == snapshot['value_header'][1]:
            assert (last['after_total'],last['after_ua']) == tuple(snapshot['header'][7:9])
            if last['finished']: binding = rebound_endpoint(snapshot,last,endpoint,endpoint_key,members)
    return dict(header=h,lineage=lineage,policy=policy,summary=summary,last=last,members=members,
                seed_word=seed,endpoint_word=endpoint,seed_key=seed_key,endpoint_key=endpoint_key,current_endpoint_binding=binding)


def archive(path, old, legacy, grant, inherited, parent, output=None):
    data = Path(path).read_bytes(); v3 = data[:8] == b'L3LOCA3\0'
    stream = old.framed(data,b'L3LOCA3\0' if v3 else b'L3LOCA2\0',b'L3LOCE3\0' if v3 else b'L3LOCE2\0')
    stream.take(8); wire = stream.record(48 if v3 else 47)
    assert wire[:3] == ((3,1,6) if v3 else (2,1,5)) and wire[4:7] == (33039,29903,14966)
    sections = [stream.take(n) for n in wire[31:37 if v3 else 36]]; stream.end()
    assert all(sections)
    h = wire[:35]+wire[37:] if v3 else wire[:35]+wire[36:]
    assert h[9] == (CHILD_W if v3 else 60000000000) and h[11] == LIMIT and h[10] <= h[9] and h[12] <= LIMIT
    assert tuple(h[14:22]) == tuple(grant['role_caps']) and h[25] == h[19]
    assert all(h[13:27]) and 0 < h[13] <= LIMIT and h[27] in (0,1)
    assert 0 < h[28] <= 100000 and 0 < h[29] <= 200000 and 0 < h[30] <= 1<<30 and 0 < h[45] <= h[44] <= 1<<30
    language,raw,vh,metadata = legacy.values_payload(sections[2],old,h[9])
    ep = old.Words(sections[3]); eh = ep.record(37)
    assert eh[:2] == (2,33039) and eh[2:6] == h[9:13] and eh[6] == 19 and eh[7] == RNG
    assert eh[11:25] == (16,1,1,101,300,2,10,3,16,128,16,100000,358801,12672320)
    assert 1 <= eh[25] <= 64 and eh[26:30] == (1,60000000000,1000000,64) and eh[35:37] == (1,8)
    assert eh[30] == 1 and eh[31] <= 4800
    durable = [ep.record(11) for _ in range(eh[30])]
    history = ep.record(eh[31]); members = ep.record(eh[32]); changed = ep.record(eh[33])
    keys = [old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34])]
    roles = ep.record(eh[34]); ep.end()
    assert not any(roles) and [(k,'M') for k in keys] == [p[0] for p in language['ports']]
    query = old.Words(sections[4]); query_cells = query.record(37); query.end(); assert query_cells == (1,)+(0,)*36
    result = dict(version=3 if v3 else 2,wire_header=wire,header=h,sections=sections,whole=sections[0],identity=sections[1],
                  language=language,raw=raw,value_header=vh,metadata=metadata,epoch=eh,durable_rows=durable,
                  epoch_tail=sections[3][37*8:],query_cells=query_cells,
                  selected=tuple(old.exact_members(old.slice_range(history,row[:2])) for row in durable))
    result['refinement'] = refinement(sections[5],result,old,inherited,parent) if v3 else None
    if output is not None:
        with Path(output).open('xb') as target: target.write(sections[0])
    return result


def preserved_parent(parent, current, old, adopted=False, previous=None):
    assert current['identity'] == parent['identity'] and current['epoch_tail'] == parent['epoch_tail']
    assert current['durable_rows'] == parent['durable_rows'] and current['query_cells'] == parent['query_cells']
    assert current['epoch'][6:37] == parent['epoch'][6:37]
    assert current['metadata'] == parent['metadata']
    assert all(a <= b for a,b in zip(current['header'][13:31],parent['header'][13:31]))
    assert current['header'][44] <= parent['header'][44] and current['header'][45] <= parent['header'][45]
    old.ordered_survivors(parent['language'],(previous or parent)['language'],current['language'],adopted)
    assert old.contexts(parent['language']) <= old.contexts(current['language']), 'an old represented semantic alternative disappeared'
    if previous is None:
        assert current['whole'] == parent['whole'] and current['language'] == parent['language']
        assert current['header'][35] == parent['header'][35] == 161


def eligibility(current):
    f = current['refinement']; r = f['last']
    return bool(f['summary']['attempts'] and r['result_revision'] == current['value_header'][1] and
                r['finished'] and r['seed_ready'] and r['prefix_ready'] and r['endpoint_choice_count'] and
                not r['cancelled'] and r['outcome'] == 2 and r['stop'] != 3 and
                current['header'][10] < CHILD_W and f['header'][2]+f['summary']['candidates_scored'] < TRIALS)


def ledger(events, prior, grant, inherited):
    w,p = prior['header'][10],prior['header'][12]
    if any(r['phase'] == 'fork_lineage' for r in events):
        r = one(events,'fork_lineage'); imported = one(events,'fork_import')
        assert r['okay'] and r['published'] and r['inspected'] and r['extra_parent_work'] == 0 and r['added_work'] == ADD_W
        assert r['parent_actual_trials'] == r['inherited_actual_trials'] == inherited
        assert r['import_work'] == r['extra_P'] >= 18 and imported['completed']
        assert imported['work'] <= r['import_work']
        p += r['import_work']; assert (r['W'],r['P']) == (w,p)
    else:
        r = one(events,'restore'); assert r['completed'] and r['restored'] and r['extra_P'] == r['work']
        p += r['work']; assert (r['W'],r['P']) == (w,p)
    calls = []
    for r in events:
        if r['phase'] == 'checkpoint':
            assert r['completed'] and r['published'] and r['source_fresh'] and r['reload_fresh']
            assert r['source_work']+r['reload_work'] <= r['work']
            p += r['work']; assert (r['W'],r['P']) == (w,p)
        elif r['phase'] == 'refinement':
            calls.append(r); assert len(calls) == 1 and (r['before_W'],r['before_P']) == (w,p)
            assert r['attempted'] and r['retained'] and not r['cancelled'] and not r['stale']
            assert 0 < r['work'] <= r['call_work_limit'] <= min(r['requested_work'],60000000000,CHILD_W-w)
            assert r['max_neighborhoods'] == 64 and r['max_spr_escapes'] == 3 and 0 < r['max_trials'] <= TRIALS-inherited
            assert sum(r[k] for k in ('preparation_work','search_work','staging_work','verification_work','control_work')) <= r['work']
            w += r['work']; assert (r['W'],r['P']) == (w,p)
            returned,last = tagged(events,'refinement_summary','returned'),tagged(events,'refinement_last','returned')
            inspected,ilast = tagged(events,'refinement_summary','inspect'),tagged(events,'refinement_last','inspect')
            assert {k:returned[k] for k in AGG} == {k:inspected[k] for k in AGG}
            assert {k:last[k] for k in LAST} == {k:ilast[k] for k in LAST}
            assert returned['candidates_scored']+inherited <= TRIALS and r['finished'] == last['finished']
            assert r['published'] == r['finished']
            assert r['adopted'] == last['adopted'] and r['outcome'] == last['outcome']
            assert last['before_work'] == r['before_W'] and last['after_work'] == w and last['work'] == r['work']
            assert last['nni_attempted']+last['spr_attempted'] <= 64 and last['spr_attempted'] <= 3
            for score in (r_ for r_ in events if r_['phase'] == 'score'):
                if score['label'] == 'source' or r['adopted']:
                    assert score['completed'] and score['UA'] <= score['TOTAL']
            if r['adopted']: assert r['published'] and last['after_total'] < last['before_total'] and last['after_total'] == last['endpoint_total']
        elif r['phase'] == 'state':
            assert (r['W'],r['P']) == (w,p) and r['W_limit'] == CHILD_W and r['P_limit'] == LIMIT
            assert r['loci'] == 1 and r['RNG'] == RNG and r['ready'] and r['retained']
        elif r['phase'] in ('budget','destroyed_budget'):
            assert r['limit'] == grant['role_caps'][ROLES.index(r['role'])]
            assert 0 <= r['scratch'] <= r['current'] <= r['peak'] <= r['limit'] and r['scratch_peak'] <= r['peak']
            if r['phase'] == 'destroyed_budget': assert not r['current']
        elif r['phase'] == 'provider': assert not r['current']
    assert one(events,'destroyed')['providers_zero'] == 1 and w <= CHILD_W and p <= LIMIT
    complete = one(events,'phase_complete'); assert not complete['acquisition_calls'] and not complete['query_calls']
    assert complete['refinement_calls'] == len(calls)
    return dict(W=w,P=p,physical_new_W=w-PARENT_W,physical_new_P=p-PARENT_P,refinement_calls=len(calls))


def measured_call(base, old, legacy, held, args, grant, parent, prior, mode, source, directory, side, forward, remaining):
    started = time.monotonic(); source_pin = held.pin(source); checker = os.fork()
    if checker == 0:
        def interrupt(signum, frame): raise RuntimeError('native stopped before independent gate')
        signal.signal(signal.SIGTERM,interrupt); status, label = 1,'prepared'
        try:
            while not (directory/'prepared.ready').exists(): remaining(); time.sleep(.1)
            events = legacy.prefix_rows(directory/'native.stdout')
            prepared = archive(directory/'prepared.local',old,legacy,grant,args.inherited,parent,directory/'prepared.pb')
            preserved_parent(parent,prepared,old,previous=None if mode == 'fork' else prior)
            if mode != 'fork':
                for key in ('whole','language','identity','epoch_tail','query_cells','refinement'):
                    assert prepared[key] == prior[key], ('restore changed',key)
                assert prepared['header'][10] == prior['header'][10] and prepared['header'][12] >= prior['header'][12]
            domain = base.metadata(events,held); binding = base.bind_whole(prepared,old,held)
            if side == 'science2': assert held.same_bytes(directory/'prepared.local',forward/'prepared.local')
            write(directory/'prepared-gate.json',dict(status='CURRENT_OWNED_FORK_OR_RESTORE_FULL_LANGUAGE_BOUND',binding=binding,
                old161_semantic_survivors=True,known_acquisition_trials=args.inherited,no_new_acquisition=True))
            remaining(); (directory/'allow-prepared').touch(exist_ok=False)
            label = 'boundary-001'
            while not (directory/(label+'.ready')).exists(): remaining(); time.sleep(.1)
            events = legacy.prefix_rows(directory/'native.stdout')
            current = archive(directory/'final.local',old,legacy,grant,args.inherited,parent,directory/(label+'.pb'))
            calls = [r for r in events if r['phase'] == 'refinement']; assert len(calls) <= 1
            adopted = bool(calls and calls[0]['adopted'])
            preserved_parent(parent,current,old,adopted,prepared)
            if calls:
                r = tagged(events,'refinement_last','returned')
                assert all(current['refinement']['last'][k] == r[k] for k in LAST)
                target = one(events,'target')
                assert target['historical_locus'] == 0 and target['members'] == read(HERE/'public-inputs.json')['target_members']
                assert prepared['language']['ports'][target['current_part']][0][0] == tuple(target['members'])
                if r['seed_ready']: assert current['refinement']['members'] == tuple(target['members'])
                assert r['seed_kind'] == (3 if mode == 'last' else 0)
                if mode == 'last': assert r['seed_identity'] == prepared['refinement']['last']['ordinal']
                assert current['refinement']['summary']['attempts'] == prepared['refinement']['summary']['attempts']+1
            else: assert current['refinement'] == prepared['refinement'] and current['whole'] == prepared['whole']
            binding = base.bind_whole(current,old,held)
            native = [r for r in events if r['phase'] == 'checkpoint'][-1]
            assert (native['source_TOTAL'],native['source_UA']) == tuple(current['header'][7:9]) == (native['reload_TOTAL'],native['reload_UA'])
            gain = current['header'][7] < prepared['header'][7]
            assert gain == adopted
            if not adopted:
                assert current['whole'] == prepared['whole'] and current['header'][7:9] == prepared['header'][7:9]
            qualification = old.qualify(held,directory/(label+'.pb'),directory,label+'-gain',current['header'][7:9],domain,remaining,native) if gain and side == 'science1' else None
            if side == 'science2': assert held.same_bytes(directory/'final.local',forward/'final.local')
            write(directory/'boundary-001-gate.json',dict(status='CURRENT_NATIVE_REFINEMENT_BOUNDARY_CHECKED',gain=gain,
                qualification=qualification,binding=binding,current_LAST_binding=current['refinement']['current_endpoint_binding']))
            remaining(); (directory/'allow-boundary-001').touch(exist_ok=False)
            write(directory/'checker-result.json',dict(status='PASS',gain=gain,qualification=qualification,binding=binding))
            status = 0
        except BaseException as exc:
            (directory/('refuse-'+label)).touch(exist_ok=False)
            write(directory/'checker-failure.json',dict(error=repr(exc),gate=label,no_retry=True))
        finally:
            write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started)); os._exit(status)
    argv = [args.adapter,mode,source,directory,grant['call_work'],args.inherited,*grant['role_caps']]
    failure = result = None
    try: result = held.run(directory,'native',argv,remaining())
    except BaseException as exc: failure = exc
    finally:
        if failure is not None:
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _, status, usage = os.wait4(checker,0)
        write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,process_drained=True,
            scope='host structural gates plus actually executed independent original-mask/four-state checks'))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status) == 0 and held.pin(source) == source_pin
    return (*result,read(directory/'checker-result.json'))


def committed(expected):
    repo = Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip() == expected
    names = ('adapter373.cpp','run_science373.py','README.md','helper-pins.json','proposed-CMake.cmake','public-inputs.json')
    for name in names:
        path = HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()]) == path.read_bytes()
    return dict(commit=expected,files=[str(HERE/name) for name in names])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('root','adapter','grant','closed371','closed369','compile-record','link-record'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--originals-commit',required=True)
    args = parser.parse_args(); started = time.monotonic()
    inputs, pins, grant = read(HERE/'public-inputs.json'),read(HERE/'helper-pins.json'),read(args.grant)
    assert not sys.flags.optimize and grant['authorized_by'] == 'Root' and grant['scope'] == 'OWNED_PARENT_CURRENT_LAST_REFINEMENT_AND_LITERAL_CONTROL'
    root = args.root.resolve(); assert str(root) == grant['root'] and grant['originals_commit'] == args.originals_commit
    assert grant['exclusive_native_reservation'] and grant['native_builds_and_checkpoint_drained'] and grant['normal_extra_P'] == 0
    assert 3600 <= grant['window_seconds'] <= 7200 and 2 <= grant['max_refinement_calls'] <= 8
    assert grant['added_work'] == ADD_W and grant['W_limit'] == CHILD_W and grant['P_limit'] == LIMIT
    assert 0 < grant['call_work'] <= 60000000000 and grant['inherited_actual_trials'] == inputs['historical_actual_trials']
    args.inherited = inputs['historical_actual_trials']
    assert args.adapter.is_absolute() and str(args.adapter) == grant['frozen_adapter_path'] and sha(args.adapter) == grant['adapter_sha256']
    assert str(args.compile_record) == grant['compile_record']['path'] and str(args.link_record) == grant['link_record']['path']
    verify(grant['compile_record']); verify(grant['link_record']); verify(grant['source_first'])  # Opaque pins only, no producer/source-review bodies.
    assert len(grant['role_caps']) == 8 and all(0 < c <= 48<<30 for c in grant['role_caps'])
    assert sum(grant['role_caps'])+75*(1<<28) <= 48<<30
    assert sha(HERE/'public-inputs.json') == grant['public_inputs_sha256'] and sha(HERE/'helper-pins.json') == grant['helper_pins_sha256']
    support_pins = [verify(item) for item in pins['completed_originals']+pins['public_contracts']+
                    [pins['science371_host'],pins['science372_host']]]
    verified = [verify(inputs[name]) for name in ('parent_archive','parent_pb','accepted_historical_audit')]
    audit = read(inputs['accepted_historical_audit']['path'])
    assert audit['status'] == 'ROOT_ACCEPTED_EXACT_HISTORICAL_COMPLETED_CANDIDATE_TRIALS' and audit['historical_actual_trials'] == args.inherited
    assert audit['parent_archive'] == inputs['parent_archive'] and audit['parent_pb'] == inputs['parent_pb']
    originals = committed(args.originals_commit)
    base = definitions(pins['science371_host'],'science373_closed371')
    legacy = definitions(pins['science372_host'],'science373_closed372')
    verify(dict(path=str(args.closed371),sha256=pins['science371_host']['sha256']))
    assert sha(args.closed369) == pins['closed369_sha256']
    closed, old, held = base.helpers(args.closed369)
    parent_path = Path(inputs['parent_archive']['path']); raw_parent = parent_path.read_bytes()
    import struct
    parent_frame = dict(archive_bytes=len(raw_parent),archive_checksum64=struct.unpack_from('<Q',raw_parent,len(raw_parent)-16)[0])
    parent_grant = dict(W_limit=60000000000,P_limit=LIMIT,role_caps=grant['role_caps'],seed=19)
    parent = archive(parent_path,old,legacy,parent_grant,args.inherited,parent_frame)
    parent.update(parent_frame)
    assert parent['whole'] == Path(inputs['parent_pb']['path']).read_bytes() and parent['header'][7:13] == (59882,2,60000000000,PARENT_W,LIMIT,PARENT_P)
    assert parent['value_header'][1] == 4 and parent['header'][35] == 161 and all(p[0][1] == 'M' for p in parent['language']['ports'])
    assert len(parent['language']['ports']) == 79
    selected = inputs['target_members']
    assert len(selected) == 209 and selected == sorted(set(selected))
    assert hashlib.sha256(json.dumps(selected,separators=(',',':')).encode()).hexdigest() == inputs['target_members_sha256_compact_JSON']
    assert parent['selected'] == (tuple(selected),)
    assert any(p[0][0] == tuple(selected) for p in parent['language']['ports'])
    root.mkdir(parents=True,exist_ok=False)
    source_pins = verified+support_pins+[verify(grant['source_first'])]+[held.pin(p) for p in (args.grant,args.adapter,args.compile_record,args.link_record,HERE/'public-inputs.json',HERE/'helper-pins.json',args.closed371,args.closed369)]
    write(root/'admission.json',dict(grant=grant,originals=originals,pins=source_pins,parent=inputs['parent_archive'],
        known_acquisition_trials=args.inherited,added_W=ADD_W,normal_extra_P=0,no_new_initialization=True,
        historical_audit_physical_cost_not_added_to_parent=True,campaign_credit=False))
    def remaining():
        result = grant['window_seconds']-(time.monotonic()-started)
        assert result > 0,'shared forward/control/qualifier deadline expired'
        return result
    forwards, plan, qualifications, calls, final_qualification, final_binding = {},[],[],[],None,None
    for side in ('science1','science2'):
        prior, source = parent,parent_path
        schedule = [('fork','fork')] if side == 'science1' else list(plan)
        at = 0
        while at < len(schedule):
            name,mode = schedule[at]; directory = root/side/name; directory.mkdir(parents=True,exist_ok=False)
            try:
                events,measurement,checked = measured_call(base,old,legacy,held,args,grant,parent,prior,mode,source,directory,side,forwards.get(name),remaining)
                actual = ledger(events,prior,grant,args.inherited)
                current = archive(directory/'final.local',old,legacy,grant,args.inherited,parent,directory/'final.pb')
                assert (actual['W'],actual['P']) == (current['header'][10],current['header'][12])
                assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb')
                binding = base.bind_whole(current,old,held); domain = base.metadata(events,held)
                if side == 'science1':
                    forwards[name] = directory; plan.append((name,mode))
                    if checked['qualification']: qualifications.append(checked['qualification'])
                    calls.extend(r for r in events if r['phase'] == 'refinement')
                    if mode != 'restore':
                        next_index = len([entry for entry in plan if entry[1] != 'restore'])
                        schedule.append((f'last-{next_index:02d}','last') if eligibility(current) and next_index < grant['max_refinement_calls'] else ('restore','restore'))
                else:
                    forward = forwards[name]
                    assert events == legacy.rows(forward/'native.stdout')
                    for file in ('native.stdout','native.stderr','prepared.local','prepared.pb','final.local','final.pb','boundary-001.pb'):
                        assert held.same_bytes(directory/file,forward/file), ('CONTROL mismatch',name,file)
                if mode == 'restore' and side == 'science1':
                    native = [r for r in events if r['phase'] == 'checkpoint'][-1]
                    matching = [q for q in qualifications if q['payload']['sha256'] == sha(directory/'final.pb')]
                    if matching:
                        final_qualification = matching[-1]; assert held.pin(final_qualification['payload']['path']) == final_qualification['payload']
                        assert held.same_bytes(directory/'final.pb',final_qualification['payload']['path'])
                    else:
                        final_qualification = old.qualify(held,directory/'final.pb',directory,'final-full-domain',current['header'][7:9],domain,remaining,native)
                        qualifications.append(final_qualification)
                    final_binding = dict(actual_final=held.pin(directory/'final.pb'),qualified=final_qualification['payload'],
                        same_window_byte_identical_alias=bool(matching),fresh_final_native_source_reload=native)
                write(directory/'result.json',dict(status='OWNED_REFINEMENT_BOUNDARY_CHECKED',measurement=measurement,ledger=actual,
                    checker=checked,summary=current['refinement']['summary'],last=current['refinement']['last'],current_whole_binding=binding,
                    old161_semantic_survivors=True,control_credit=0,campaign_credit=False))
                prior,source = current,directory/'final.local'; remaining(); at += 1
            except BaseException as exc:
                write(directory/'failure.json',dict(status='STOP_PRESERVE_ACTUAL_PREFIX_NO_RETRY_REFILL',error=repr(exc),
                    source=str(source),reported_prefix=legacy.prefix_rows(directory/'native.stdout'),
                    unknown_unreported_internal_prefix=not any(r.get('phase') == 'destroyed' for r in legacy.prefix_rows(directory/'native.stdout')),
                    qualified_checkpoints_only=[p.name for p in directory.glob('*.local')],campaign_credit=False))
                raise
    assert all(held.pin(p['path']) == p for p in source_pins); remaining()
    final = archive(root/'science1/restore/final.local',old,legacy,grant,args.inherited,parent)
    retained = old.contexts(final['language'])-old.contexts(parent['language'])
    summary = final['refinement']['summary']
    write(root/'result.json',dict(status='OWNED_PARENT_CURRENT_LAST_FULL_DOMAIN_AND_LITERAL_CONTROL_QUALIFIED',
        TOTAL=final['header'][7],UA=final['header'][8],target=59699,gap=max(0,final['header'][7]-59699),
        W=final['header'][10],P=final['header'][12],W_limit=CHILD_W,P_limit=LIMIT,
        physical_new_W_per_arm=final['header'][10]-PARENT_W,physical_new_P_per_arm=final['header'][12]-PARENT_P,
        physical_new_W_both_arms=2*(final['header'][10]-PARENT_W),physical_new_P_both_arms=2*(final['header'][12]-PARENT_P),
        inherited_parent_W_not_multiplied=PARENT_W,inherited_parent_P_not_multiplied=PARENT_P,historical_audit_cost_separate=True,
        inherited_actual_trials=args.inherited,joint_actual_trials=args.inherited+summary['candidates_scored'],
        native_schedule=plan,refinement_calls=calls,summary=summary,last=final['refinement']['last'],
        old161_semantic_survivors=True,retained_new_exact_contexts=len(retained),retained_parts=len({v[0] for v in retained}),
        whole_gain=59882-final['header'][7],final_qualification=final_qualification,final_qualification_binding=final_binding,
        actual_independent_payload_qualifications=len(qualifications),CONTROL_same_schedule=True,CONTROL_credit=0,
        global_optimum_claim=False,forced_gain=False,NNI_plateau=bool(final['refinement']['last']['nni_plateau']),
        SPR_plateau=bool(final['refinement']['last']['spr_plateau']),
        continuation_eligible_at_stop=eligibility(final),
        stop_scope='latest literal part/neighborhood result only; no whole-tree/global convergence or next-domain selection',
        elapsed_seconds=time.monotonic()-started,
        shared_window_seconds=grant['window_seconds'],campaign_credit=False))


if __name__ == '__main__': main()
