"""Reconstruct the grant sets and availability of quoted offers independently."""
from collections import defaultdict
from typing import NamedTuple

from b29_reply_verify import key_table, record, rows


def sources(work, root):
    return {'B32': root/'larch3-A32-B32.KvjqtxmH/enrichment',
            'B33': root/'larch3-A33-B33.E0k2xWC6/enrichment', 'B34': work.parent/'enrichment'}


class Plan(NamedTuple):
    flow: list
    rights: dict
    banks: list
    purchases: list
    payments: dict
    matched: int


def inventory(source, fresh, build):
    draws = list(rows(source/'draws.tsv'))
    assert len(draws) == 20
    limits, total = [0], 0
    for i, d in enumerate(draws):
        assert int(d['stream']) == i and int(d['first_probe']) == total
        if fresh:
            assert int(d['arm']) == 1+(i % 3 if i < 12 else i % 2)
            assert int(d['seed']) == (i//3 if i < 12 else 4+(i-12)//2)
        else:
            assert int(d['arm']) == (1 if i < 4 else i % 4)
        total += int(d['draws'])
        limits.append(total)
    streams = [set() for _ in draws]
    first, double, appearance = {}, set(), {}
    last, k = -1, 0
    with (source/'packets.tsv').open() as f:
        assert next(f).split() == 'source probe lower upper proxy'.split()
        for line in f:
            src, probe, lo, hi, _ = map(int, line.split())
            assert src == 0 and last < probe < total and lo != hi
            last = probe
            while probe >= limits[k+1]:
                k += 1
            if lo and hi:
                appearance.setdefault((lo, hi), k)
                if k == 0 and not double:
                    double.update((lo, hi))
            for x in lo, hi:
                if x:
                    streams[k].add(x)
                    if k == 0 and len(first) < 32:
                        first[x] = None
    assert len(first) == 32 and len(double) == 2
    assert all(len(s) == int(d['rights']) for s, d in zip(streams, draws, strict=True))
    union = set.union(*streams)
    assert min(union) == 1 and max(union) == len(union) == build['permissions']
    names = {x for q in appearance for x in q}
    splits = {}
    with (source/'claims.tsv').open() as f:
        assert next(f).split() == 'parent left right'.split()
        for n, line in enumerate(f, 1):
            if n in names:
                splits[n] = line.split()
    assert n == len(union)
    all_offers = defaultdict(set)
    for lower, upper in appearance:
        mid = splits[lower][0]
        assert mid in splits[upper][1:]
        all_offers[mid].add((lower, upper))
    index = record(source/'roles/index.tsv')
    assert index['distinct_doubles'] == len(appearance) and index['groups'] == len(all_offers)
    stock = {m: q for m, q in all_offers.items() if len(q) >= 2}
    banks = [{m: {q for q in sale if appearance[q] < end} for m, sale in stock.items()}
             for end in (1, 12 if fresh else 4)] + [stock]
    return banks, streams, list(first), double, union


def endpoints(source, fresh):
    expected = {}
    for r in rows(source/'counts.tsv'):
        stage, panel, arm = (int(r[k]) for k in ('stage', 'panel', 'arm'))
        if stage == 0 and (fresh or panel == 0):
            name = 'YRX'[arm-1]+str(panel)
        elif fresh and panel == 3 and stage in (2, 6):
            name = ''.join('YRX'[int(x)-1] for x in str(arm))+'-all'
        else:
            continue
        assert name not in expected
        expected[name] = int(r['rights']), int(r['count'])
    assert len(expected) == (21 if fresh else 1)
    return expected


def reconstruct(old, source, output):
    fresh = output.name == 'B34'
    initial = record(old/'full/batches.tsv')
    final = record(source/'full/batches.tsv')
    build = record(output/'build.tsv')
    assert initial['best'] == final['best'] == 629
    assert (build['states'], build['arcs']) == (final['live_states'], final['live_rules'])
    assert build['first_grants'] == initial['live_rules'] == build['arcs'] - build['placements']
    banks, streams, first, double, union = inventory(source, fresh, build)
    expected = endpoints(source, fresh)
    matched = len(expected)
    expected['expand'] = expected['Y0']
    for name in ('start', 'hide', 'reveal', 'recover'):
        expected[name] = 0, initial['optimum']
    if fresh:
        expected.update(repeat=expected['RR-all'], union=(len(union), final['optimum']), reset=expected['start'])
    payments = defaultdict(list)
    for r in rows(output/'basket.tsv'):
        payments[r['stage']].append((r['middle'], *(int(r[k]) for k in ('l0', 'u0', 'l1', 'u1', 'quote'))))
    assert set(payments) <= {'one', 'joint', 'follow'}
    jobs = {}

    def add(name, parent, *sets):
        assert name not in jobs and (parent == '-' or parent in jobs)
        jobs[name] = parent, sets

    add('start', '-')
    if fresh:
        joint, = [r for r in rows(source/'roles/counts.tsv') if r['policy'] == 'all']
        expected['joint'] = int(joint['slots']), int(joint['count'])
        add('one', 'start')
        add('joint', 'start')
        if 'follow' in payments:
            add('follow', 'joint')
        add('double', 'start', double)
    for n in ((1, 8, 32) if fresh else (8,)):
        add('A'+str(n), 'start', set(first[:n]))
    add('hide', 'start')
    add('reveal', 'hide')
    add('recover', 'reveal')
    add('Y0', 'start', streams[0])
    add('expand', 'hide', streams[0])
    if fresh:
        for i in range(1, 12):
            add('YRX'[i % 3]+str(i//3), 'start', streams[i])
        for j, arm in enumerate('YRX'):
            add(arm+'-all', 'start', *streams[j:12:3])
            for i, second in enumerate('YR'):
                add(arm+second+'-all', arm+'-all', *streams[12+i::2])
                if arm+second == 'RR':
                    add('repeat', 'RR-all', *streams[13::2])
                    add('union', 'RR-all', union)
                    add('reset', 'union')
    flow = list(rows(output/'flow.tsv'))
    assert [r['stage'] for r in flow] == list(jobs)
    counts, rights, buys = {}, {}, []
    for r in flow:
        stage = r['stage']
        parent, submitted = jobs[stage]
        assert r['from'] == parent
        previous = rights.get(parent, set())
        old_count, old_active = counts.get(parent, (initial['optimum'], initial['live_rules']))
        new_count, active = counts[stage] = int(r['new']), int(r['active'])
        assert old_count == int(r['old'])
        if stage in payments:
            batch = payments[stage]
            slots = {x for (_, *ops, _) in batch for x in ops}
            assert batch and len(slots) == 4*len(batch)
            assert slots.isdisjoint(previous)
            submitted = [slots]
            amount = sum(row[-1] for row in batch)
            gain = new_count-old_count
            assert gain >= amount > 0
            if stage == 'joint':
                assert amount == int(joint['isolated'])
            if len(batch) == 1:
                assert gain == amount
            buys.append([stage, len(batch), len(slots), amount, gain-amount, gain])
        current = rights[stage] = set() if stage == 'reset' else previous.union(*submitted)
        assert int(r['submitted']) == sum(map(len, submitted))
        assert int(r['added']) == len(current-previous) and int(r['rights']) == len(current)
        assert int(r['edges']) >= int(r['added']) >= 0
        if stage == 'reset':
            assert active == initial['live_rules'] and old_count > new_count
        else:
            assert active == old_active+int(r['edges']) <= build['arcs']
            assert old_count <= new_count <= final['optimum']
            assert (old_count == new_count) == (current == previous)
        for k in 'changed_inside', 'changed_outside':
            assert 0 <= int(r[k]) <= build['states']
            assert (int(r[k]) == 0) == (current == previous)
        if stage in expected:
            assert (len(current), new_count) == expected.pop(stage)
    assert not expected
    return Plan(flow, rights, banks, buys, payments, matched)
