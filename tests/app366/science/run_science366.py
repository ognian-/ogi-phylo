#!/usr/bin/env python3
"""Root-only bounded serial STARTMAT acquisition. Author never executes it.

Run after coherent source-first review, original review/local commit, Release
build and Root's native-lane drainage. Logs survive failures and hard stops.
"""
import argparse
import collections
import gzip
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

MAT = Path('/home/ogi-agent/matsen/larch/data/startmat/startmat_no_ancestral.pb.gz')
REF = Path('/home/ogi-agent/matsen/larch/data/startmat/refseq.txt.gz')
MAT_SHA = 'b4386d3063f60acbc3f9671f0c26dea8238af3b30deab0459f8e7999d3d6341c'
REF_SHA = '7967bb554ba007ae65589f1f16a8f59dbd154c8b15b8439ef96576ae76a00073'
OLD_OBS = Path('/home/ogi-agent/github/ogi-phylo-results/startmat-rs-drewqsup/verify_observations.py')
MIB = 1 << 20
NONE = (1 << 64)-1

def pin(file):
    file = Path(file); h = hashlib.sha256()
    with file.open('rb') as f:
        for block in iter(lambda: f.read(MIB), b''):
            h.update(block)
    return dict(path=str(file.resolve()), bytes=file.stat().st_size, sha256=h.hexdigest())

def write(file, value):
    with Path(file).open('x') as f:
        json.dump(value, f, indent=2); f.write('\n')

def same_bytes(a, b):
    if Path(a).stat().st_size != Path(b).stat().st_size:
        return False
    with Path(a).open('rb') as x, Path(b).open('rb') as y:
        while True:
            left, right = x.read(MIB), y.read(MIB)
            if left != right:
                return False
            if not left:
                return True

def limits():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    # Process headroom is separate from the8--16GiB initial working allowance.
    resource.setrlimit(resource.RLIMIT_AS, (64 << 30, 64 << 30))

def run(directory, label, argv, timeout):
    """Direct logs plus exact per-command wait4 wall/CPU/RSS; kill AND drain."""
    stdout, stderr = directory/(label+'.stdout'), directory/(label+'.stderr')
    started = time.monotonic(); interrupted = None; hard_timeout = False
    process = None; usage = None; status = None
    with stdout.open('xb') as out, stderr.open('xb') as err:
        process = subprocess.Popen(list(map(str, argv)), stdin=subprocess.DEVNULL,
            stdout=out, stderr=err, start_new_session=True, preexec_fn=limits)
        try:
            while True:
                pid, status, usage = os.wait4(process.pid, os.WNOHANG)
                if pid:
                    break
                if time.monotonic()-started >= timeout:
                    hard_timeout = True
                    os.killpg(process.pid, signal.SIGKILL)
                    _, status, usage = os.wait4(process.pid, 0)
                    break
                time.sleep(.1)
        except BaseException as exc:
            interrupted = exc
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            _, status, usage = os.wait4(process.pid, 0)
        process.returncode = os.waitstatus_to_exitcode(status)
    result = dict(argv=list(map(str, argv)), exit_code=process.returncode,
        hard_timeout=hard_timeout, wall_seconds=time.monotonic()-started,
        user_seconds=usage.ru_utime, system_seconds=usage.ru_stime,
        peak_rss_kib=usage.ru_maxrss, measurement_scope='this direct child incl its waited descendants; wait4; runner RSS excluded',
        process_group_drained=True, stdout=pin(stdout), stderr=pin(stderr))
    write(directory/(label+'.measurement.json'), result)
    if interrupted is not None:
        raise interrupted
    assert process.returncode == 0 and not hard_timeout, (label, result)
    # The observation helper emits pretty JSON; adapters/checker emit JSONL.
    text = stdout.read_text()
    try:
        rows = [json.loads(text)]
    except json.JSONDecodeError:
        rows = [json.loads(line) for line in text.splitlines() if line.startswith('{')]
    assert rows, (label, 'no JSON evidence')
    return rows, result

def one(rows, phase):
    found = [r for r in rows if r.get('phase') == phase]
    assert len(found) == 1, (phase, len(found))
    return found[0]

def destroyed(rows):
    r = one(rows, 'destroyed')
    assert r['result'] == r['current_bytes'] == 0, r

def varint(data, at):
    value = shift = 0
    while True:
        assert at < len(data) and shift < 70
        byte = data[at]; at += 1; value |= (byte & 127) << shift
        if byte < 128:
            return value, at
        shift += 7

def fields(data):
    at = 0
    while at < len(data):
        key, at = varint(data, at); field, wire = key >> 3, key & 7
        assert field
        if wire == 0:
            value, at = varint(data, at)
        elif wire == 2:
            size, at = varint(data, at); value = data[at:at+size]
            assert len(value) == size; at += size
        elif wire in (1, 5):
            size = 8 if wire == 1 else 4; value = data[at:at+size]
            assert len(value) == size; at += size
        else:
            raise ValueError(('wire', wire))
        yield field, wire, value

def newick_tree(text):
    """Independent iterative original Newick parser; names remain raw bytes."""
    children, names, stack = {}, {}, []
    cursor = 0; root = None; last = None; want_node = True
    def label():
        nonlocal cursor
        if cursor < len(text) and text[cursor] == 39:
            cursor += 1; out = bytearray()
            while True:
                assert cursor < len(text)
                c = text[cursor]; cursor += 1
                if c == 39:
                    if cursor < len(text) and text[cursor] == 39:
                        out.append(39); cursor += 1
                    else:
                        return bytes(out)
                else:
                    out.append(c)
        begin = cursor
        while cursor < len(text) and text[cursor] not in b'(),:;':
            cursor += 1
        return text[begin:cursor].strip()
    while cursor < len(text):
        if want_node:
            node = len(children); children[node] = []; names[node] = []
            if stack:
                children[stack[-1]].append(node)
            else:
                assert root is None; root = node
            if text[cursor] == 40:
                stack.append(node); cursor += 1; continue
            value = label(); assert value; names[node] = [value]; last = node
            want_node = False
        if cursor < len(text) and text[cursor] == 58:
            cursor += 1
            while cursor < len(text) and text[cursor] not in b',);':
                cursor += 1
        assert cursor < len(text)
        c = text[cursor]; cursor += 1
        if c == 44:
            assert stack; want_node = True
        elif c == 41:
            assert stack; last = stack.pop(); label(); want_node = False
        elif c == 59:
            assert not stack and cursor == len(text); return root, children, names
        else:
            raise ValueError(('Newick punctuation', c, cursor))
    raise ValueError('missing Newick semicolon')

def topology_hash(root, children, names, policy=None):
    """SHA only identifies topology after exact original-domain comparison.

    Binary children are unordered; input multiway child order determines which
    left-comb grouping is built BEFORE this unordered binary representation.
    """
    order, todo, seen = [], [root], set()
    while todo:
        node = todo.pop(); assert node not in seen; seen.add(node); order.append(node)
        todo.extend(reversed(children[node]))
    digest, minimum = {}, {}
    for node in reversed(order):
        if not children[node]:
            assert len(names[node]) == 1
            name = names[node][0]; minimum[node] = name
            digest[node] = hashlib.sha256(b'L'+len(name).to_bytes(8, 'little')+name).digest()
            continue
        assert not names[node]
        child_order = list(children[node])
        if policy == 'lexical':
            child_order.sort(key=lambda n: minimum[n])
        minimum[node] = min(minimum[n] for n in child_order)
        current = digest[child_order[0]]
        for child in child_order[1:]:
            a, b = sorted((current, digest[child])); current = hashlib.sha256(b'B'+a+b).digest()
        digest[node] = current
    assert seen == set(children)
    return digest[root].hex()

def native_topology(file):
    fs = list(fields(Path(file).read_bytes())); children, names, incoming = {}, {}, set()
    for f, w, value in fs:
        if f == 2:
            row = list(fields(value)); node = next(v for q, qw, v in row if q == 1)
            assert node not in children; children[node] = []; names[node] = [v for q, qw, v in row if q == 2]
    for f, w, value in fs:
        if f != 1:
            continue
        row = list(fields(value)); scalar = {q: v for q, qw, v in row if qw == 0}
        parent, child = scalar[2], scalar[4]
        assert parent in children and child in children and child not in incoming
        children[parent].append(child); incoming.add(child)
    roots = set(children)-incoming; assert len(roots) == 1
    ua = roots.pop(); assert len(children[ua]) == 1 and not names[ua]
    root = children[ua][0]; del children[ua]; del names[ua]
    assert all(len(c) in (0, 2) for c in children.values())
    return topology_hash(root, children, names)

def audit_observation_helper_domain(payload, usher=False):
    """The closed helper's forward undo is safe only for unique edge sites.

    This fresh audit is a precondition, never inferred from an older PASS.
    The independent four-state checker supports repeated writes regardless.
    """
    fs = list(fields(gzip.open(payload,'rb').read() if usher else Path(payload).read_bytes()))
    records = [v for f,w,v in fs if f == (2 if usher else 1)]
    for record in records:
        mutations = [v for f,w,v in fields(record) if f == (1 if usher else 5)]
        coordinates = [next(v for f,w,v in fields(mutation) if f == 1) for mutation in mutations]
        assert len(coordinates) == len(set(coordinates)), ('closed observation helper requires unique edge coordinates',str(payload))
    return dict(path=str(payload),records=len(records),unique_mutation_coordinates_per_record=True)

def raw_domain(rows, policy, original):
    original_root, expected_children, expected_names = original
    records = [r for r in rows if r.get('phase') == 'raw_node']
    actual = {r['id']: r for r in records}; assert len(actual) == len(records)
    root = one(rows, 'raw_order_root')['root']; assert actual[root]['kind'] == 0
    assert len(actual[root]['children']) == 1 and not actual[root]['names']
    root = actual[root]['children'][0][1]
    todo = [(original_root, root)]; seen = set()
    while todo:
        a, b = todo.pop(); assert b not in seen; seen.add(b)
        row = actual[b]
        assert [bytes.fromhex(n) for n in row['names']] == expected_names[a]
        clades = [x[0] for x in row['children']]
        assert clades == sorted(set(clades))
        assert len(row['children']) == len(expected_children[a])
        todo.extend(zip(expected_children[a], [x[1] for x in row['children']]))
    assert len(seen)+1 == len(actual)
    logical = [r for r in rows if r.get('phase') == 'logical_name']
    logical.sort(key=lambda r: r['rank']); names = [bytes.fromhex(r['hex']) for r in logical]
    expected = sorted(n[0] for n in expected_names.values() if n)
    assert len(names) == len(set(names)) == 33039 and names == expected
    geometry = one(rows, 'domain'); assert (geometry['leaves'], geometry['sites'], geometry['classes']) == (33039, 29903, 14966)
    weights = {r['id']: r for r in rows if r.get('phase') == 'class'}
    sites = {r['site']: r['class'] for r in rows if r.get('phase') == 'site_class'}
    counts = collections.Counter(sites.values())
    assert set(sites) == set(range(1, 29904)) and len(weights) == 14966
    assert all(counts[k] == v['weight'] and sites[v['site']] == k for k, v in weights.items())
    return dict(policy=policy, exact_raw_order_name_domain=True,
        expected_resolved_topology=topology_hash(*original, policy), names=[n.hex() for n in names],
        weights=weights, site_class=sites)

def frames(file, directory):
    """Closed format2 framing only; complete byte aliases need full comparison."""
    data = Path(file).read_bytes(); at = 0
    def raw(size):
        nonlocal at
        assert 0 <= size <= len(data)-at
        value = data[at:at+size]; at += size; return value
    def word():
        return struct.unpack('<Q', raw(8))[0]
    assert raw(8) == b'L3PBANK\0'
    header = tuple(word() for _ in range(17)); assert header[:2] == (2, 1) and header[3] <= 63
    mode, count, total = word(), word(), word(); assert mode == 1 and 1 <= count <= 64 and total <= 100000
    partitions = [tuple(word() for _ in range(6)) for _ in range(count)]
    members = []
    for _ in range(3):
        size = word(); assert 1 <= size <= 33039
        members.append([raw(word()).hex() for _ in range(size)])
    payloads = []
    for ordinal in range(header[3]+1):
        actual, normalization, objective, size = word(), word(), word(), word()
        assert actual == ordinal and normalization in (0, 1, 2) and objective == 1
        payload = directory/f'bank-frame-{ordinal}.pb'; payload.write_bytes(raw(size)); payloads.append(payload)
    assert raw(8) == b'L3PBEND\0' and at == len(data)
    return dict(header=header, partitions=partitions, members=members, payloads=list(map(str, payloads)))

def vectors(vector, domain, output):
    """Keep full-site oracle vectors and actual production class/weight mapping.

    Class mapping is production metadata, not the independent scoring domain.
    Each class comparison is explicit; scoring still visits all29903 sites.
    """
    classes = {}; total = ua = 0
    with Path(vector).open() as f:
        assert f.readline().strip().split('\t') == ['site','reference','inside_A','inside_C','inside_G','inside_T','total','ua']
        for wanted, line in enumerate(f, 1):
            values = line.rstrip('\n').split('\t'); assert len(values) == 8 and int(values[0]) == wanted
            costs = tuple(map(int, values[2:])); total += costs[-2]; ua += costs[-1]
            key = domain['site_class'][wanted]
            if key in classes:
                assert classes[key] == costs, ('class vector mismatch', key, wanted)
            else:
                classes[key] = costs
        assert wanted == 29903
    with Path(output).open('x') as f:
        f.write('class\trepresentative_site\tweight\tinside_A\tinside_C\tinside_G\tinside_T\tunit_total\tunit_ua\tweighted_total\tweighted_ua\n')
        for key, costs in sorted(classes.items()):
            row = domain['weights'][key]; weight = row['weight']
            f.write('\t'.join(map(str, (key,row['site'],weight,*costs,weight*costs[-2],weight*costs[-1])))+'\n')
    assert sum(domain['weights'][key]['weight']*row[-2] for key,row in classes.items()) == total
    assert sum(domain['weights'][key]['weight']*row[-1] for key,row in classes.items()) == ua
    return dict(total=total, ua=ua, sites=29903, classes=len(classes), weighted_scope='actual production class/site mapping; four-state oracle scores every coordinate independently')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--adapter', type=Path, required=True); p.add_argument('--sankoff', type=Path, required=True)
    p.add_argument('--source-gate', type=Path, required=True); p.add_argument('--originals-commit', required=True)
    p.add_argument('--output', type=Path, required=True); p.add_argument('--seconds', type=float, default=3600)
    p.add_argument('--group-timeout', type=float, default=5400)
    p.add_argument('--experiment-work', type=int, default=200000000000000)
    p.add_argument('--group-work', type=int, default=30000000000000)
    p.add_argument('--max-groups', type=int, default=4); p.add_argument('--seed', type=int, default=20261109)
    p.add_argument('--control', choices=('best','lexical','input'), default='best')
    args = p.parse_args(); root = args.output; root.mkdir(parents=True, exist_ok=False)
    assert args.seconds > 0 and args.group_timeout > 0 and args.max_groups >= 1
    assert args.originals_commit and len(args.originals_commit) == 40
    gate = json.loads(args.source_gate.read_text()); assert gate.get('original_acquisition_authorized_after_this_utc') is True
    inputs = [MAT, REF, OLD_OBS, args.adapter, args.sankoff, args.source_gate, Path(__file__),
              Path(__file__).with_name('checker_selftest366.py'), Path(__file__).with_name('acquire366.cpp'),
              Path(__file__).with_name('sankoff366.cpp')]
    pinned = [pin(f) for f in inputs]; assert pin(MAT)['sha256'] == MAT_SHA and pin(REF)['sha256'] == REF_SHA
    write(root/'input-pins.json', dict(inputs=pinned, originals_commit=args.originals_commit,
        working_memory_plan='8--16GiB allowance; measured peak RSS is per command;64GiB AS headroom and48GiB workspace conservative LIMIT reservation are not observed RSS',
        root_native_reservation='Root must drain competing native jobs before this runner; every native/scorer process here is serial'))
    selftest = Path(__file__).with_name('checker_selftest366.py')
    run(root, 'checker-selftest', [sys.executable, '-I', '-B', selftest, '--checker', args.sankoff, '--output', root/'checker-selftest'], 180)
    mat_fields = list(fields(gzip.open(MAT, 'rb').read())); original = newick_tree(next(v for f,w,v in mat_fields if f == 1))
    original_helper_audit = audit_observation_helper_domain(MAT,usher=True)
    assert not any(f == 3 for f,w,v in mat_fields), 'closed full observation helper requires no condensed groups'
    controls = {}; verified = []; domain = None
    def unchanged():
        assert [pin(r['path']) for r in pinned] == pinned, 'immutable source/tool/input changed'
    def qualify(payload, directory, label, expected=None):
        unchanged()
        alias = next((r for r in verified if same_bytes(payload, r['path'])), None)
        if alias is not None:
            if expected is not None:
                assert (alias['score']['total'],alias['score']['ua']) == expected
            alias['aliases'].append(str(payload)); return alias
        helper_audit = audit_observation_helper_domain(payload)
        obs, _ = run(directory, label+'-original-observations', [sys.executable, '-I', '-B', OLD_OBS, MAT, REF, payload], 1200)
        assert obs[0]['status'] == 'PASS'
        checked = obs[0]['outputs'][0]
        assert checked['leaves'] == 33039 and checked['reference_sites'] == 29903 and checked['implied_leaf_site_masks'] == 987965217
        vector = directory/(label+'.sites.tsv')
        scored, measure = run(directory, label+'-independent-fourstate', [args.sankoff, payload, vector], 1800)
        assert len(scored) == 1 and scored[0]['status'] == 'PASS'
        score = scored[0]; assert score['method'] == 'independent_four_state_sankoff_raw_allele_masks'
        assert (score['leaves'],score['sites'],score['allowed_masks']) == (33039,29903,987965217)
        assert sum(score['mask_histogram']) == 987965217 and score['mask_histogram'][0] == 0
        mapped = vectors(vector, domain, directory/(label+'.weighted.tsv'))
        assert (mapped['total'],mapped['ua']) == (score['total'],score['ua'])
        if expected is not None:
            assert (score['total'],score['ua']) == expected
        reloaded, _ = run(directory, label+'-fresh-reload', [args.adapter,'reload',payload], 1200)
        destroyed(reloaded); fresh = one(reloaded,'fresh_reload')
        assert fresh['completed'] and (fresh['leaves'],fresh['sites'],fresh['classes']) == (33039,29903,14966)
        assert (fresh['total'],fresh['ua']) == (score['total'],score['ua'])
        row = dict(**pin(payload),aliases=[str(payload)],score=score,vector=pin(vector),mapped=mapped,measure=measure,
                   closed_observation_helper_preconditions=dict(original=original_helper_audit,candidate=helper_audit))
        verified.append(row); unchanged(); return row
    for policy in ('lexical','input'):
        directory = root/policy; directory.mkdir()
        rows, measure = run(directory,'raw-control',[args.adapter,'raw',MAT,REF,policy,directory],1800)
        destroyed(rows); actual_domain = raw_domain(rows,policy,original)
        if domain is None:
            domain = actual_domain
        else:
            assert actual_domain['names'] == domain['names'] and actual_domain['weights'] == domain['weights'] and actual_domain['site_class'] == domain['site_class']
        pb = directory/'control.pb'; assert native_topology(pb) == actual_domain['expected_resolved_topology']
        cp = one(rows,'raw_owned_checkpoint'); assert cp['verified'] and cp['published']
        expected = (59918,2) if policy == 'lexical' else None
        checked = qualify(pb,directory,'control',expected)
        assert (cp['total'],cp['ua']) == (cp['reload_total'],cp['reload_ua']) == (checked['score']['total'],checked['score']['ua'])
        controls[policy] = dict(path=str(pb), score=checked['score']['total'],ua=checked['score']['ua'],measure=measure,
            topology=native_topology(pb), exact_ordered_raw_domain=True, normalization=one(rows,'raw_direct_resolution'))
    write(root/'controls.json',dict(controls=controls,input_resolution_gain=controls['lexical']['score']-controls['input']['score'],
        scope='Resolution controls only; neither starting-score difference is optimization/adoption gain'))
    selected = min(controls, key=lambda name:(controls[name]['score'],0 if name=='lexical' else 1)) if args.control == 'best' else args.control
    start = Path(controls[selected]['path']); calibration, calibration_measure = run(root,'calibration',[args.adapter,'calibrate',start],1800)
    destroyed(calibration); cal = one(calibration,'calibration'); loci = [r for r in calibration if r.get('phase')=='calibration_locus']
    assert loci and len({tuple(r['members']) for r in loci}) == len(loci)
    assert cal['loci_completed'] == len(loci)
    assert all(13 <= r['leaves'] <= 100 and r['classes']==14966 and r['active_classes']+r['invariant_classes']==14966 for r in loci)
    assert max(r['eligible_moves'] for r in loci) == cal['maximum_actual_initial_eligible_moves']
    trials = cal['conservative_trial_allowance']; assert trials > 512
    groups = []; cumulative_work = 0; cumulative_moves = 0; unique_members = set(); seed = args.seed
    search_started = time.monotonic(); used_search_wall = 0.0; previous = None; winning_input = None
    for ordinal in range(args.max_groups):
        if ordinal and (used_search_wall >= args.seconds or cumulative_work >= args.experiment_work):
            break
        group = root/f'group-{ordinal:02d}'; group.mkdir()
        work = min(args.group_work,args.experiment_work-cumulative_work)
        if work <= 0:
            break
        if previous is None:
            command = [args.adapter,'start',start,group,seed,8,work,trials]
        else:
            command = [args.adapter,'resume',previous/'final.bank',previous/'final.builder',previous/'final.plan',group,seed,8,work,trials]
        # Save the exact pre-winning input command, including complete pair.
        input_boundary = dict(command=list(map(str,command)), seed=seed, previous=str(previous) if previous else None)
        rows, measured = run(group,'acquire',command,args.group_timeout); destroyed(rows)
        r = one(rows,'trajectory'); boundary = one(rows,'published_boundary')
        assert r['published'] and r['domains_committed'] and r['seed_verified'] and r['final_verified'] and not r['cancelled']
        assert r['min']==13 and r['max']==100 and r['starts']==10 and r['sweeps']==3 and r['perturbations']==1
        assert r['temporary_capacity']==16 and r['retain_per_locus']==2 and r['max_keys']==128 and r['max_trials']>512
        assert r['max_work']<=work and r['after_sources']<=64 and r['work']<=work
        assert r['score'] <= (groups[-1]['trajectory']['score'] if groups else controls[selected]['score'])
        assert r['work']==r['seed_work']+r['index_work']+r['selector_work']+r['locus_work']+r['final_work']+r['publication_work']
        assert boundary['observer_failed']==0 and boundary['next_rng']==r['next_rng_state'] and boundary['work']==r['work']
        assert r['loci_published']<=8 and r['loci_published']<=r['loci_committed']<=r['loci_attempted']<=8
        member_events = {event['locus']:event for event in rows if event.get('phase')=='private_members'}
        local_events = {event['locus']:event for event in rows if event.get('phase')=='private_local'}
        published = [row for row in rows if row.get('phase')=='locus' and row['committed'] and row['ordinal']<r['loci_published']]
        assert len(published)==r['loci_published']
        group_sets = []
        for row in published:
            i = row['ordinal']; event = member_events[i]; members = tuple(event['members'])
            assert len(members)==event['count']==row['leaves'] and members==tuple(sorted(set(members)))
            assert row['whole_locus'] and row['slot']==NONE
            assert row['local_endpoints']==row['retained_endpoints']+row['discarded_endpoints'] and row['retained_endpoints']<=2
            assert local_events[i]['active_classes']+local_events[i]['invariant_classes']==14966
            actual_starts = [s for s in rows if s.get('phase')=='private_start' and s['locus']==i]
            assert len(actual_starts)==row['starts_attempted'] and sum(bool(s['start_duplicate']) for s in actual_starts)==row['start_duplicates']
            assert all(s['ordinal']==0 or s['perturbations']>=1 or s['no_eligible'] for s in actual_starts if s['completed'] and not s['start_duplicate'])
            group_sets.append(members)
        assert len(group_sets)==len(set(group_sets)), 'same-request exact member repetition'
        fresh = sum(m not in unique_members for m in group_sets); unique_members.update(group_sets)
        roster = frames(group/'final.bank',group)
        assert len(roster['payloads'])==r['after_sources'] and same_bytes(group/'final.pb',roster['payloads'][0]), 'whole PB differs from actual BANK carrier'
        checked = qualify(group/'final.pb',group,'final',(r['score'],r['ua_score']))
        # Every retained whole source is gated. This includes every saved strict
        # adoption and is stronger than qualifying only final improved scores.
        for i,payload in enumerate(roster['payloads']):
            qualify(Path(payload),group,f'roster-{i}')
        cumulative_work += r['work']; cumulative_moves += r['moves_scored']; seed = r['next_rng_state']
        used_search_wall += r['total_ns']/1e9
        outside_phases = ('native_reload_source_retired','bank_prepare','builder_prepare','bank_restore',
                          'builder_restore','bank_checkpoint','builder_checkpoint','owned_checkpoint_after_domain_retirement')
        phase_costs = {phase:dict(work=sum(event.get('work',0) for event in rows if event.get('phase')==phase),
                                elapsed_ns=sum(event.get('elapsed_ns',0) for event in rows if event.get('phase')==phase))
                       for phase in outside_phases}
        row = dict(ordinal=ordinal,trajectory=r,measurement=measured,roster=roster,fresh_exact_sets=fresh,
            repeated_prior_call_sets=len(group_sets)-fresh,exact_member_sets=[list(m) for m in group_sets],
            cumulative_trajectory_work=cumulative_work,cumulative_moves=cumulative_moves,cumulative_unique_member_sets=len(unique_members),
            separate_preparation_persistence_phases=phase_costs,
            input_boundary=input_boundary,continuation_history='ordinary matched BANK/builder+exact PLAN; no discarded local keys/start histories or in-flight resume')
        groups.append(row); write(group/'qualified-boundary.json',row)
        if winning_input is None or r['score'] < winning_input['score']:
            winning_input = dict(score=r['score'],group=str(group),input_boundary=input_boundary)
        previous = group
        if r['after_sources']+3>64 or not r['loci_published']:
            break
    assert groups and winning_input is not None
    # Deterministic winning-boundary replay consumes the same bounded command,
    # never an invented reset RNG/work state. It is separately timed/persisted.
    replay = root/'winning-replay'; replay.mkdir()
    command = list(winning_input['input_boundary']['command']); command[-5] = str(replay)
    replay_rows,_ = run(replay,'replay',command,args.group_timeout); destroyed(replay_rows)
    winner = Path(winning_input['group']); replay_r = one(replay_rows,'trajectory')
    winning_row = next(g for g in groups if g['ordinal']==int(winner.name.split('-')[-1]))['trajectory']
    for name in ('final.pb','final.bank','final.builder','final.plan'):
        assert same_bytes(winner/name,replay/name), ('deterministic boundary differs',name)
    assert replay_r['next_rng_state']==winning_row['next_rng_state']
    qualify(replay/'final.pb',replay,'replayed-final',(replay_r['score'],replay_r['ua_score']))
    unchanged()
    best = min(g['trajectory']['score'] for g in groups)
    write(root/'science-result.json',dict(status='PASS_BOUNDED_ACQUISITION_FRESH_ORIGINAL_OBSERVATIONS_AND_INDEPENDENT_FOURSTATE',
        selected_control=selected,controls=controls,groups=groups,calibration=cal,calibration_measurement=calibration_measure,
        verified_payloads=verified,winning_replay=str(replay),exact_winning_pair_PLAN_PB_RNG_replay=True,
        cumulative_trajectory_work=cumulative_work,calibration_work=cal['work'],cumulative_moves=cumulative_moves,
        actual_reported_trajectory_seconds=used_search_wall,requested_trajectory_seconds=args.seconds,
        actual_native_group_seconds=sum(g['measurement']['wall_seconds'] for g in groups),
        elapsed_pilot_and_gates_seconds=time.monotonic()-search_started,
        best_total=best,ua=next(g['trajectory']['ua_score'] for g in groups if g['trajectory']['score']==best),
        search_gain=controls[selected]['score']-best,target_59699_attained=best<=59699,gap=max(0,best-59699),
        coverage='proper whole13--100 loci; exact within-call member exclusion; exact observed cross-call union/repetition counts; no inferred discarded-history union',
        stop_scope='bounded groups/source/WORK/wall admission, not whole-tree SPR plateau or unrestricted optimality; workers_requested is not CPU-overlap evidence',
        source_history='owned output after raw and search/domain retirement, fresh-process reload; all exact-byte-distinct retained whole PBs have fresh original-MAT/reference and independent4state gates',
        completion_credit=False))

if __name__ == '__main__':
    main()
