"""Recalculate the sampled tables and the price certificates from integer vectors."""
from collections import Counter, defaultdict
from fractions import Fraction
from itertools import product

from b29_reply_verify import must_reject, rows


def numbers(row, name):
    return () if row[name] == '-' else tuple(map(int, row[name].split(',')))


def dot(a, b):
    return sum(x * y for x, y in zip(a, b, strict=True))


def prices(row, age):
    """Check all enabled numeric cells, even ones absent from the positive menu."""
    k, lower = int(row['width']), int(row['lower'])
    enabled, inside, outside, mass, single, h, v, offered = (
        numbers(row, age + '_' + name) for name in
        ('enabled', 'in', 'out', 'mass', 'single', 'contact', 'price', 'offers'))
    size = len(enabled)
    upper = size - lower
    assert k == len(inside) == len(outside) > 0 and min(lower, upper) > 0
    assert len(single) == size and len(h) == len(v) == lower * upper and len(mass) == size * k
    assert set(enabled) <= {0, 1} and min((*inside, *outside, *mass)) >= 0
    left, right = [inside], [outside]
    vectors = [mass[i:i + k] for i in range(0, len(mass), k)]
    for i, vector in enumerate(vectors):
        assert single[i] == dot(vector, outside if i < lower else inside)
        if enabled[i]:
            (left if i < lower else right).append(vector)
        else:
            assert not any(vector)
    for i, j in product(range(lower), range(upper)):
        q, u = i * upper + j, j + lower
        assert h[q] == dot(vectors[i], vectors[u])
        assert v[q] == (single[i] + single[u] + h[q] if enabled[i] and enabled[u] else 0)
    assert list(offered) == sorted(set(offered)) and all(h[q] > 0 for q in offered)
    if row['panel'] in ('ambiguous', 'heldout'):
        assert not any((*inside, *outside)) and tuple(q for q, x in enumerate(h) if x) == offered
    return (enabled, offered), left, right, (*h, *v), h, vectors


def factor(left, right, new_left, new_right):
    """Use exact fractions here, independently of the native pivot tests."""
    factors = set()
    for a, b, x, y in zip(zip(*left), zip(*right), zip(*new_left), zip(*new_right), strict=True):
        if any(bool(p) != bool(q) for p, q in zip((*a, *b), (*x, *y), strict=True)):
            return None
        l = {Fraction(q, p) for p, q in zip(a, x, strict=True) if p}
        r = {Fraction(q, p) for p, q in zip(b, y, strict=True) if p}
        if len(l) > 1 or len(r) > 1:
            return None
        factors.update(i * j for i in l for j in r)
    return next(iter(factors)) if len(factors) == 1 else None


def code(ratio):
    return 2 if ratio is None else int(ratio != 1)


def example(row):
    ma, la, ra, va, contacts, before = prices(row, 'before')
    mb, lb, rb, vb, current, after = prices(row, 'after')
    assert all(not b or a for a, b in zip(ma[0], mb[0], strict=True))
    assert len(va) == len(vb)
    if ma != mb:
        proof = decision = 3
    else:
        f = factor(la, ra, lb, rb)
        proof = code(f)
        ratios = {Fraction(y, x) for x, y in zip(va, vb, strict=True) if x}
        decision = 0 if va == vb else (1 if len(ratios) == 1 and
            all(bool(x) == bool(y) for x, y in zip(va, vb, strict=True)) else 2)
        if f is not None:
            assert decision == proof and all(x * f == y for x, y in zip(va, vb, strict=True))
    assert int(row['proof']) == proof and int(row['decision']) == decision
    category = row['category']
    if category == 'split':
        lower = int(row['lower'])
        upper = len(mb[0]) - lower
        current_by_old = defaultdict(set)
        for q, old in enumerate(contacts):
            if mb[0][q // upper] and mb[0][lower + q % upper]:
                current_by_old[old].add(current[q])
        assert any(len(group) > 1 for group in current_by_old.values())
    elif category == 'invalid':
        lower = int(row['lower'])
        first = {}
        for r, v in enumerate(before):
            if ma[0][r]:
                first.setdefault((r < lower, v), r)
        assert any(mb[0][i] and mb[0][j] and after[i] != after[j]
                   for i, v in enumerate(before) if ma[0][i]
                   for j in [first[i < lower, v]])
    elif category == 'missed':
        assert proof == 2 and decision < 2
    else:
        assert category in ('menu', 'unchanged', 'scaled')
        assert {'menu': 3, 'unchanged': 0, 'scaled': 1}[category] == proof


def controls(path):
    # Different scale factors per coordinate can give a common product.
    a, b = [(2, 1), (3, 0)], [(1, 1), (0, 4)]
    x, y = [(4, 3), (6, 0)], [(3, 2), (0, 8)]
    assert factor(a, b, x, y) == 6
    assert factor(a, b, x, [(3, 2), (1, 8)]) is None  # revived coordinate
    assert factor(a, b, x, [(3, 3), (0, 12)]) is None  # 6 versus 9
    # The test is sufficient. A rotation of mass can preserve every dot.
    assert factor([(1, 2)], [(1, 1)], [(2, 1)], [(1, 1)]) is None
    assert dot((1, 2), (1, 1)) == dot((2, 1), (1, 1))
    seen = set()
    tally = Counter()
    for r in rows(path):
        key = r['stage'], r['panel'], r['category']
        assert key not in seen
        example(r)
        if not seen:
            wrong = list(numbers(r, 'after_contact'))
            wrong[0] += 1
            must_reject(example, dict(r, after_contact=','.join(map(str, wrong))))
            must_reject(example, dict(r, proof='9'))
        seen.add(key)
        tally[r['category']] += 1
    assert tally['scaled'] and tally['split']
    return tally


def catalog(path):
    """Disjoint physical offers at each tested clade, with canonical split identities."""
    keys, names = set(), set()
    groups = defaultdict(lambda: defaultdict(list))
    for r in rows(path):
        panel, m, side = r['panel'], int(r['middle'], 16), r['side']
        parent, left, n = int(r['parent'], 16), int(r['left'], 16), int(r['name'])
        assert panel in ('ambiguous', 'heldout') and side in ('lower', 'upper')
        assert 0 < left < parent and parent & left == left and int(r['placements']) > 0
        assert (parent == m if side == 'lower' else m in (left, parent ^ left))
        assert (m, n) not in names and (m, parent, left) not in keys
        names.add((m, n))
        keys.add((m, parent, left))
        groups[panel][m, side].append((n, int(r['placements'])))
    totals = {}
    for panel, members in groups.items():
        middles = {m for m, _ in members}
        cells = 0
        for m in middles:
            lo, hi = members[m, 'lower'], members[m, 'upper']
            assert lo and hi
            if panel == 'heldout':
                assert all(2 <= len(v) <= 8 and sorted(v, reverse=True) == v for v in (lo, hi))
                assert (m, 'lower') in groups['ambiguous']
            else:
                assert len(lo) <= 6 and len(hi) <= 6
            cells += len(lo) * len(hi)
        totals[panel] = (len(middles), cells, sum(n for group in members.values() for _, n in group))
    return totals
