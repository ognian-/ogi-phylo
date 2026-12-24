"""Rebuild d10 grants from packet order, independently of native chart IDs."""
from collections import defaultdict

from b29_reply_verify import key_table, record, rows


def histories(source, build):
    draws = list(rows(source/'draws.tsv'))
    assert len(draws) == 20
    offsets = []
    top = 0
    for i, d in enumerate(draws):
        assert i == int(d['stream']) and top == int(d['first_probe'])
        assert int(d['arm']) == (1 if i < 4 else i % 4)
        assert int(d['seed']) == (i if i < 4 else 4 + (i-4)//4)
        offsets.append(top)
        top += int(d['draws'])
    offsets.append(top)
    limit = 50_000
    streams = [set() for _ in draws]
    shared = [[] for _ in draws]
    tiny = [{} for _ in range(4)]
    first = [set() for _ in range(4)]
    pairs = set()
    k, last = 0, -1
    with (source/'packets.tsv').open() as f:
        assert next(f).split() == 'source probe lower upper proxy'.split()
        for line in f:
            src, probe, lo, hi, _ = map(int, line.split())
            assert src == 0 and last < probe < top and (lo or hi) and lo != hi
            last = probe
            while probe >= offsets[k+1]:
                k += 1
            if lo and hi:
                pairs.add((lo, hi))
                if k < 4 and not first[k]:
                    first[k].update((lo, hi))
            for x in lo, hi:
                if x:
                    streams[k].add(x)
                    if k < 4 and len(tiny[k]) < 32:
                        tiny[k][x] = None
            if k >= 4 and probe - offsets[k] < limit:
                shared[k].append((probe-offsets[k], lo, hi))
    assert shared[4::4] == shared[5::4] == shared[6::4] == shared[7::4]
    common = [{x for _, l, u in events for x in (l, u) if x} for events in shared[4::4]]
    assert all(len(s) == int(d['rights']) for s, d in zip(streams, draws, strict=True))
    assert all(len(s) == 2 for s in first) and all(len(s) == 32 for s in tiny)
    union = set.union(*streams)
    assert min(union) == 1 and max(union) == len(union) == build['permissions']
    names = {x for q in pairs for x in q}
    splits = {}
    with (source/'claims.tsv').open() as f:
        assert next(f).split() == 'parent left right'.split()
        for n, line in enumerate(f, 1):
            if n in names:
                splits[n] = line.split()
    assert n == len(union)
    offers = defaultdict(set)
    for l, u in pairs:
        m = splits[l][0]
        assert m in splits[u][1:]
        offers[m].add((l, u))
    native = record(source/'roles/index.tsv')
    assert len(pairs) == native['distinct_doubles'] and len(offers) == native['groups']
    offers = {m: q for m, q in offers.items() if len(q) >= 2}
    jobs = {}

    def add(name, parent, *sets):
        assert parent == 'start' or parent in jobs
        assert name not in jobs
        jobs[name] = parent, sets

    add('one', 'start')
    add('joint', 'start')
    add('follow', 'joint')
    for j in range(4):
        add('double'+str(j), 'start', first[j])
        for n in (1, 4, 8, 32):
            add(f'A{j}-{n}', 'start', set(list(tiny[j])[:n]))
    for j in range(4):
        add(f'I{j}', 'start', streams[j])
        add(f'S{j}', f'I{j}', common[j])
        for i, arm in enumerate('CYRF'):
            add(arm+str(j), f'S{j}', streams[4+4*j+i])
    add('base', 'start', *streams[:4])
    add('S-all', 'base', *common)
    for arm in 'YRFC':
        add(arm+'-all', 'S-all', *streams[4+'CYRF'.index(arm)::4])
    add('repeat', 'C-all', *streams[4::4])
    add('union', 'C-all', union)
    return offers, jobs


def acquisition(source, flow):
    """Check cumulative totals even when acquisition had a different path."""
    expected = {}
    for r in rows(source/'counts.tsv'):
        stage, i, arm = (int(r[k]) for k in ('stage', 'panel', 'arm'))
        if stage in (0, 1, 3):
            name = {0: 'I', 1: 'CYRF'[arm], 3: 'S'}[stage]+str(i)
        elif i == 3 and stage in (6, 2, 4):
            name = {2: 'CYRF'[arm]+'-all', 4: 'S-all', 6: 'base'}[stage]
        else:
            continue
        assert name not in expected
        expected[name] = int(r['rights']), int(r['count'])
    assert len(expected) == 30
    for r in flow:
        if r['stage'] in expected:
            assert (int(r['rights']), int(r['new'])) == expected.pop(r['stage'])
    assert not expected


def branch_checks(old, source, output):
    initial = record(old/'full/batches.tsv')
    final = record(source/'full/batches.tsv')
    build = record(output/'build.tsv')
    assert initial['best'] == final['best'] == 629
    assert (build['states'], build['arcs']) == (final['live_states'], final['live_rules'])
    assert build['first_grants'] == initial['live_rules'] == build['arcs'] - build['placements']
    offers, jobs = histories(source, build)
    joint, = [r for r in rows(source/'roles/counts.tsv') if r['policy'] == 'all']
    expected = {'joint': (int(joint['slots']), int(joint['count']))}
    isolated = int(joint['isolated'])
    expected['union'] = build['permissions'], final['optimum']
    basket = defaultdict(list)
    for r in rows(output/'basket.tsv'):
        slot = tuple(int(r[q]) for q in ('l0', 'u0', 'l1', 'u1', 'quote'))
        basket[r['stage']].append((r['middle'], *slot))
    assert set(basket) <= {'one', 'joint', 'follow'}
    if 'follow' not in basket:
        del jobs['follow']
    flow = list(rows(output/'flow.tsv'))
    assert [r['stage'] for r in flow] == list(jobs)
    work = key_table(output/'work.tsv', 'stage', 'method')
    times = key_table(output/'time.tsv', 'stage', 'part', 'method')
    needed = {('start', 'setup', q) for q in ('read', 'project', 'boards', 'shared')}
    counts = {'start': (initial['optimum'], initial['live_rules'])}
    sets = {'start': set()}
    buys = []
    for r in flow:
        stage = r['stage']
        parent, submitted = jobs[stage]
        assert r['from'] == parent
        if not submitted:
            batch = basket[stage]
            slots = {x for (_, *ops, _) in batch for x in ops}
            assert batch and len(slots) == 4*len(batch)
            assert slots.isdisjoint(sets[parent])
            submitted = [slots]
            amount = sum(row[-1] for row in batch)
            gain = int(r['new'])-int(r['old'])
            assert gain >= amount > 0
            if stage == 'joint':
                assert amount == isolated
            if len(batch) == 1:
                assert gain == amount
            buys.append([stage, len(batch), len(slots), amount, gain-amount, gain])
        rights = sets[stage] = sets[parent].union(*submitted)
        assert int(r['submitted']) == sum(map(len, submitted))
        assert int(r['added']) == len(rights)-len(sets[parent]) and int(r['rights']) == len(rights)
        assert 0 <= int(r['added']) <= int(r['edges'])
        old_total, prior_active = counts[parent]
        assert int(r['old']) == old_total
        new_total, active = counts[stage] = int(r['new']), int(r['active'])
        assert active == prior_active+int(r['edges']) <= build['arcs']
        for k in 'added', 'edges', 'changed_inside', 'changed_outside':
            assert (int(r[k]) == 0) == (stage == 'repeat')
        assert 0 <= int(r['changed_inside']) <= build['states']
        assert 0 <= int(r['changed_outside']) <= build['states']
        assert old_total <= new_total <= final['optimum'] and (old_total == new_total) == (stage == 'repeat')
        full = work.pop((stage, 'full'))
        assert full['inside'] == active and full['outside'] == 2*active and not full['seeds']
        assert full['read_up'] == full['read_down'] == build['arcs']
        delta = work.pop((stage, 'scan'))
        assert delta['read_up'] == build['arcs'] and delta['seeds'] == delta['inside']+int(r['edges'])
        assert delta['outside'] <= full['outside'] and delta['read_down'] <= full['read_down']
        for mode in 'activate', 'full', 'scan':
            needed.add((stage, 'counts', mode))
        if stage == 'repeat':
            assert rights == sets['C-all'] and new_total == counts['C-all'][0]
        if stage in expected:
            assert (len(rights), new_total) == expected.pop(stage)
    for stage in counts:
        needed.update((stage, 'unpaid', k) for k in ('full-prices', 'full-choose'))
    assert times.keys() == needed and not expected and not work
    assert all(r['cpu_ns'] > 0 for r in times.values())
    return flow, sets, offers, counts, basket, buys
