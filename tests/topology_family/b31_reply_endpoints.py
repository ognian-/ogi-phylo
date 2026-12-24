"""Reconstruct ambiguous union prices from the unmodified physical chart."""
from array import array
from collections import Counter, defaultdict
from itertools import combinations

from b29_reply_verify import emit, record, rows
from b30_reply_control import catalog as original_catalog


def catalog(path, prior=None):
    """Separate literal split identities from chart-local menu ordinals."""
    counts = original_catalog(path / 'catalog.tsv')
    all_slots = {}
    local = set()
    roles = defaultdict(lambda: defaultdict(list))
    for file in ('catalog', 'dense'):
        for r in rows(path / (file + '.tsv')):
            panel, m, side = r['panel'], r['middle'], r['side']
            parent, left, n = r['parent'], r['left'], int(r['name'])
            assert (panel == 'dense') == (file == 'dense')
            assert (m, n) not in local and (m, parent, left) not in all_slots
            assert 0 < int(left, 16) < int(parent, 16)
            assert int(parent, 16) & int(left, 16) == int(left, 16)
            assert int(r['placements']) > 0
            if side == 'lower':
                assert parent == m
            else:
                assert side == 'upper' and int(m, 16) in (int(left, 16), int(parent, 16) ^ int(left, 16))
            if prior is not None and panel == 'dense':
                assert (m, parent, left) not in prior
            local.add((m, n))
            all_slots[m, parent, left] = panel, side, n, int(r['placements'])
            roles[panel, m][side].append(n)
    dense = [s for (panel, _), s in roles.items() if panel == 'dense']
    assert 0 < len(dense) <= 24
    for s in dense:
        for side in ('lower', 'upper'):
            assert 8 <= len(s[side]) <= 12 and s[side] == sorted(s[side])
    counts['dense'] = (len(dense), sum(len(s['lower'])*len(s['upper']) for s in dense),
                       sum(v[3] for v in all_slots.values() if v[0] == 'dense'))
    return all_slots, roles, counts


def reconstruct(source, slots):
    """Inside and outside in Python, using physical child IDs even on repeated spans."""
    header = record(source / 'full/batches.tsv')
    inside, codes, stops = [], [], [0]
    x, y = array('I'), array('I')
    first = {}
    widths = Counter()
    tips = 0
    with (source / 'full/restricted.tsv').open('rb') as f:
        assert f.readline().strip() == b'state\tmask\tnamed_count\tchildren'
        for line in f:
            node, label, expected, children = line.rstrip().split(b'\t')
            i = len(inside)
            assert i == int(node)
            index = first.setdefault(label.decode(), i)
            codes.append(index)
            widths[index] += 1
            if children == b'-':
                total = 1
                tips += 1
            else:
                total = 0
                for item in children.split(b','):
                    a, b = map(int, item.split(b'/'))
                    total += inside[a] * inside[b]
                    x.append(a)
                    y.append(b)
            assert int(expected) == total > 0
            inside.append(total)
            stops.append(len(x))
    assert len(inside) == header['live_states'] and inside[-1] == header['optimum']
    assert header['roots'] == 1 and tips == 297
    assert len(x) == len(y) == header['live_rules']
    observed = [None] * len(inside)
    vectors = {}
    for (m, parent, left), (panel, side, name, placements) in slots.items():
        p, q, base = first[parent], first[left], first[m]
        assert widths[base] > 1
        if observed[p] is None:
            observed[p] = defaultdict(list)
        mass = [0] * widths[base]
        trace = [base, mass, 0]
        observed[p][q].append(trace)
        vectors[panel, m, side, name] = (placements, trace)
    outside = [0] * len(inside)
    outside[-1] = 1
    for i in reversed(range(len(inside))):
        assert outside[i] > 0
        group = observed[codes[i]]
        oi = outside[i]
        for j in range(stops[i], stops[i+1]):
            a, b = x[j], y[j]
            oa, ob = oi * inside[b], oi * inside[a]
            outside[a] += oa
            outside[b] += ob
            if group is not None:
                for trace in group.get(codes[a], ()):
                    base, mass, _ = trace
                    if base == codes[i]:
                        mass[i-base] += inside[a] * inside[b]
                    elif base == codes[a]:
                        mass[a-base] += oa
                    else:
                        assert base == codes[b]
                        mass[b-base] += ob
                    trace[2] += 1
    assert dot(inside, outside) == (2*tips-1)*inside[-1]
    for key, (placements, (_, vector, observed_n)) in vectors.items():
        assert placements == observed_n
        yield [*key, placements, ','.join(map(str, vector))]


def endpoint(source, path, slots, check):
    if not check:
        emit(path / 'vectors.tsv', 'panel middle side name placements vector'.split(),
             reconstruct(source, slots), False)
    expected = {(p, m, side, n): count for (m, _, _), (p, side, n, count) in slots.items()}
    vectors = {}
    for r in rows(path / 'vectors.tsv'):
        key = r['panel'], r['middle'], r['side'], int(r['name'])
        assert expected.pop(key) == int(r['placements'])
        mass = tuple(map(int, r['vector'].split(',')))
        assert min(mass) >= 0 and max(mass) > 0
        vectors[key] = mass
    assert not expected
    return vectors


def dot(a, b):
    return sum(x*y for x, y in zip(a, b, strict=True))


def plus(a, b):
    return tuple(x+y for x, y in zip(a, b, strict=True))


def pairs(sides, vectors):
    """All tied leads, and the highest one in each of the three patterns."""
    lower, upper = sides['lower'], sides['upper']
    prices = {(l, u): dot(vectors[l], vectors[u]) for l in lower for u in upper}
    offers = [q for q, h in prices.items() if h]
    ready = [q for q in offers if any(set(q).isdisjoint(r) for r in offers)]
    patterns = {}
    ties = []
    for a, b in combinations(ready, 2):
        if prices[a] != prices[b]:
            continue
        ties.append((a, b))
        k = 0 if a[0] == b[0] else 1 if a[1] == b[1] else 2
        if k not in patterns or prices[a] > prices[patterns[k][0]]:
            patterns[k] = (a, b)
    return prices, offers, ties, [patterns[k] for k in sorted(patterns)]


def name(pair):
    return ','.join(map(str, pair))


def replay(panel, roles, vectors, ties, decisions, summary):
    """Enumerate all legal continuations and test full vectors of named winners."""
    lead_rows = {r['middle']: r for r in ties}
    groups = defaultdict(list)
    for r in decisions:
        groups[r['middle']].append(r)
    totals = Counter()
    assert len(lead_rows) == len(ties)
    for (kind, middle), sides in roles.items():
        if kind != panel:
            continue
        inputs = {n: vectors[panel, middle, side, n] for side, slots in sides.items() for n in slots}
        prices, offers, tied, leads = pairs(sides, inputs)
        totals['contacts'] += len(prices)
        totals['positive'] += len(offers)
        totals['lead_ties'] += len(tied)
        if tied:
            row = lead_rows.pop(middle)
            assert row['leads'] == '|'.join(name(a) + '/' + name(b) for a, b in tied)
        offers.sort(key=lambda q: (-prices[q], q))
        for (a, b), record in zip(leads, groups.pop(middle, ()), strict=True):
            assert name(a) == record['lead0'] and name(b) == record['lead1']
            values = {}
            for side, (l, u) in enumerate((a, b)):
                choices = {}
                for x, y in offers:
                    if l == x or u == y:
                        continue
                    value = dot(plus(inputs[l], inputs[x]), plus(inputs[u], inputs[y]))
                    choices[x, y] = value
                    values[side, x, y] = value
                best = max(choices.values())
                assert record['second'+str(side)] == '|'.join(name(q) for q, v in choices.items() if v == best)
            first = max(values, key=values.get)
            assert first == tuple(int(record[k]) for k in ('ordered', 'lower', 'upper'))
            assert values[first] == int(record['chosen'])
            assert int(record['maxima']) == sum(v == values[first] for v in values.values())
            assert int(record['paths']) == len(values)
            totals['paths'] += len(values)
            totals['cases'] += 1
            totals['strict'] += values[first] > next(iter(values.values()))
    assert not lead_rows and not groups
    assert all(totals[k] == summary[k] for k in ('contacts', 'positive', 'lead_ties', 'cases', 'paths', 'strict'))
    return [totals[k] for k in ('contacts', 'positive', 'lead_ties', 'cases', 'paths', 'strict')]
