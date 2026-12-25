"""Reissue permission names, offers and every paid branch from the two acquisitions."""
from collections import Counter, defaultdict
from itertools import islice
from typing import NamedTuple

from b29_reply_verify import record, rows
from b35_reply_trace import remote_input


ARMS = (1, 3, 6, 9)
LENGTHS = (1, 4, 8, 16, 32, 64, 128, 256, 512, 1024)
WINDOWS = ('start', 'P1', 'D1')
PAID = ('stage count purchases grants edges first_middle repeat_middle consecutive returning '
        'isolated interactions gain next').split()


class Plan(NamedTuple):
    flow: list
    rights: dict
    banks: list
    payments: dict
    terminal: str
    native: dict


def inventory(source, fresh, build):
    draws = list(rows(source/'draws.tsv'))
    assert len(draws) == (32 if fresh else 20)
    limits = [0]
    for i, d in enumerate(draws):
        assert int(d['stream']) == i and int(d['first_probe']) == limits[-1]
        if fresh:
            assert int(d['arm']) == ARMS[i % 4] and int(d['seed']) == i//4
        else:
            assert int(d['arm']) == 1+(i % 3 if i < 12 else i % 2)
        limits.append(limits[-1]+int(d['draws']))
    streams = [set() for _ in range(4)]
    arrival, appearance = {}, {}
    last, k = -1, 0
    union = bytearray(build['permissions']+1)
    sizes = Counter()
    seen = set()
    with (source/'packets.tsv').open() as f:
        assert next(f).split() == 'source probe lower upper proxy'.split()
        for line in f:
            src, probe, lo, hi, _ = map(int, line.split())
            assert src == 0 and last < probe < limits[-1] and lo != hi
            last = probe
            while probe >= limits[k+1]:
                sizes[k] = len(seen)
                seen.clear()
                k += 1
            if lo and hi:
                appearance.setdefault((lo, hi), k)
            for x in lo, hi:
                if x:
                    assert 0 < x < len(union)
                    seen.add(x)
                    union[x] = 1
                    if k < 4:
                        streams[k].add(x)
                    if k == 0 and len(arrival) < 1024:
                        arrival[x] = None
    sizes[k] = len(seen)
    assert union.count(1) == build['permissions'] and len(arrival) == 1024
    assert all(sizes[i] == int(d['rights']) for i, d in enumerate(draws))
    names = {x for q in appearance for x in q}
    splits = {}
    with (source/'claims.tsv').open() as f:
        assert next(f).split() == 'parent left right'.split()
        for n, line in enumerate(f, 1):
            if n in names:
                splits[n] = line.split()
    assert n == build['permissions']
    if fresh:
        remote_input(appearance, splits)
    all_offers = defaultdict(set)
    for lower, upper in appearance:
        mid = splits[lower][0]
        assert mid in splits[upper][1:]
        all_offers[mid].add((lower, upper))
    index = record(source/'roles/index.tsv')
    assert index['distinct_doubles'] == len(appearance) and index['groups'] == len(all_offers)
    stock = {m: q for m, q in all_offers.items() if len(q) >= 2}
    banks = [{m: {q for q in sale if appearance[q] < end} for m, sale in stock.items()}
             for end in (1, 16 if fresh else 12)] + [stock]
    return banks, streams, list(arrival)


def reconstruct(old, source, output):
    fresh = output.name == 'B35'
    initial = record(old/'full/batches.tsv')
    final = record(source/'full/batches.tsv')
    build = record(output/'build.tsv')
    assert initial['best'] == final['best'] == 629
    assert (build['states'], build['arcs']) == (final['live_states'], final['live_rules'])
    assert build['first_grants'] == initial['live_rules'] == build['arcs'] - build['placements']
    banks, streams, first = inventory(source, fresh, build)
    native, = [r for r in rows(source/'roles/counts.tsv') if r['policy'] == 'all']
    endpoints = {'start': (0, initial['optimum']), 'P1': (int(native['slots']), int(native['count']))}
    extra = {}
    if fresh:
        for n in LENGTHS:
            extra['A'+str(n)] = set(first[:n])
        for arm, acquired in zip(ARMS, streams, strict=True):
            extra['D'+str(arm)] = acquired
    else:
        previous = source.parent/'replies'
        for r in rows(previous/'B34/flow.tsv'):
            if r['stage'] in ('joint', 'follow'):
                stage = {'joint': 'P1', 'follow': 'P2'}[r['stage']]
                endpoints[stage] = int(r['rights']), int(r['new'])
        other, = rows(previous/'reply-extra.tsv')
        assert other['market'] == '4640' and int(other['purchases']) == 1
        endpoints['P3'] = endpoints['P2'][0]+4, int(other['count'])
        endpoints['P4'] = endpoints['P3'][0]+4, int(other['count'])+int(other['next_gain'])
    payments = defaultdict(list)
    for r in rows(output/'basket.tsv'):
        payments[r['stage']].append((r['middle'], *(int(r[k]) for k in ('l0', 'u0', 'l1', 'u1', 'quote'))))
    names = ['P'+str(i+1) for i in range(len(payments))]
    assert names == list(payments) and names
    flow = list(rows(output/'flow.tsv'))
    assert [r['stage'] for r in flow] == ['start', *names, *extra]
    counts, rights = {}, {}
    previous = '-'
    for r in flow:
        stage = r['stage']
        parent = 'start' if stage in extra else previous
        assert r['from'] == parent
        previous = stage
        old_rights = rights.get(parent, set())
        old_count, old_active = counts.get(parent, (initial['optimum'], initial['live_rules']))
        new_count, active = counts[stage] = int(r['new']), int(r['active'])
        assert old_count == int(r['old'])
        if stage in payments:
            batch = payments[stage]
            slots = {x for (_, *ops, _) in batch for x in ops}
            assert batch and len(slots) == 4*len(batch)
            assert all(item[-1] > 0 for item in batch)
            amount = sum(row[-1] for row in batch)
            gain = new_count-old_count
            assert gain >= amount > 0
            if stage == 'P1':
                assert amount == int(native['isolated'])
            if len(batch) == 1:
                assert gain == amount
        else:
            slots = extra.get(stage, set())
        assert not slots & old_rights
        current = rights[stage] = old_rights | slots
        assert int(r['submitted']) == int(r['added']) == len(slots)
        assert int(r['rights']) == len(current) and int(r['edges']) >= len(slots)
        assert active == old_active+int(r['edges']) <= build['arcs']
        assert old_count <= new_count <= final['optimum']
        assert (old_count == new_count) == (stage == 'start')
        for k in 'changed_inside', 'changed_outside':
            assert 0 <= int(r[k]) <= build['states']
            assert (int(r[k]) == 0) == (stage == 'start')
        if stage in endpoints:
            assert (len(current), new_count) == endpoints.pop(stage)
    assert not endpoints
    return Plan(flow, rights, banks, dict(payments), names[-1], native)


def first_counts(source, flow):
    """Only panel zero's four initial draws belong to this study."""
    data = {r['stage']: r for r in flow}
    for i, (row, arm) in enumerate(zip(islice(rows(source/'counts.tsv'), 4), ARMS, strict=True)):
        assert row['stage'] == row['panel'] == row['prior_rights'] == '0'
        assert int(row['stream']) == i and int(row['arm']) == arm
        x = data['D'+str(arm)]
        assert row['offered'] == row['added'] == row['rights'] == x['rights']
        assert row['prior'] == x['old'] and row['count'] == x['new']
        assert int(row['gain']) == int(x['new'])-int(x['old'])
