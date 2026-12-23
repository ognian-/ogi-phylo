"""Minimum-cost integer cover of affordable 3-mark price combinations in box 3."""
from collections import Counter
from functools import cache
from itertools import product

from a23_joint_mixed import check, job
from a24_d2_verify import packed
from a24_joint_exchange import SECOND


def vectors(s):
    # A tuple is the exact excess of 12, 3, 4, 6, 7. Mark 4 represents two sites.
    return [(a, b, d, x, y) for a, b, d, x, y in product(range(s+1), repeat=5)
            if d % 2 == 0 and a+b+d+x+y <= s]


def cost(q, name):
    a, b, d, x, y = q
    # At budget one, chart 347 explicitly measures only y=0.
    return {'12': a, '34': b+d, '67': x+y, '124': a+d, '347': b+d+2*y}[name]


def solve(grid, target, s, fallback):
    domain = vectors(s)
    options = {}
    for (k, name, cap), raw in grid.items():
        for p in range(min(s, cap)+1):
            # If p is the observed price and total spend >= h, a resolution
            # belongs to a bucket whose shifted credit is >= T+h.
            for h in range(p, s+1 if k else p+1):
                mask = sum(1 << i for i, q in enumerate(domain)
                           if cost(q, name) == p and sum(q) >= h)
                if not mask:
                    continue
                value = sum(raw[target+u, p] for u in range(max(s-k, h), s+k+1))
                if value < fallback:
                    term = value, (k, name, cap, p, h)
                    options[mask] = min(options.get(mask, term), term)
    sets = [[(v, m, term) for m, (v, term) in options.items() if m >> i & 1]
            for i in range(len(domain))]
    if not all(sets):
        return fallback, ()

    @cache
    def search(needed):
        if not needed:
            return 0, ()
        i = min((i for i in range(len(domain)) if needed >> i & 1), key=lambda x: len(sets[x]))
        best = fallback, ()
        for v, m, term in sets[i]:
            if v >= best[0]:
                continue
            remaining, other = search(needed & ~m)
            if remaining+v < best[0]:
                best = remaining+v, (term,)+other
        return best
    return search((1 << len(domain))-1)


def verify(grid, target, s, fallback, quote):
    value, terms = quote
    if not terms:
        check(value == fallback, 'wrong fallback')
        return
    total = sum(v for k, name, cap, p, h in terms
                for (u, t), v in grid[k, name, cap].items()
                if t == p and abs(u-target-s) <= k and u >= target+h)
    check(total == value <= fallback, 'wrong offer total')
    check(all(0 <= p <= cap and p <= h <= s for k, name, cap, p, h in terms),
          'unobserved price')
    for q in vectors(s):
        check(any(p == cost(q, name) and sum(q) >= h for k, name, cap, p, h in terms),
              'uncovered spend vector')


def enhance(data, target, grid, before, ledger):
    # These groups price disjoint physical sites. Overlapping histograms
    # are used as alternative observations of each tuple of costs.
    row, groups = job(data, 3, 'mx218_1167')
    check(row['target'] == target and [t['remove'] for t in groups] ==
          [[121], [23], [574], [274, 469], [], [218], [1167]], 'changed groups')
    check(not {s for t in groups for s in t['remove']}.intersection(s for pair in SECOND for s in pair),
          'overlapping price')
    old = data/'larch3-A23-B23.7YViPMG3/joint'
    expenses = dict(grid)
    for name, cap, file in (('34', 2, '3-34-2-m'), ('67', 1, '3-67-1-mx218_1167')):
        values = Counter()
        for (c, a, b, p), v in packed(old/(file+'.json')).items():
            check(0 <= p <= cap, 'unexpected A23 prices')
            values[c, p] += v
        expenses[0, name, cap] = values
    # A nested subset of grants moves credit only upwards. An unobserved
    # price can be bounded by every possible predecessor at the same price.
    for name, cap, code in [('12', 4, ''), ('34', 4, ''), ('67', 2, 'm1135x218_1167')]:
        source, earlier = job(data, 3, code)
        check(all(set(x[2]) <= set(y[2]) for x,y in zip(source['probes'], row['probes'])),
              'non-nested credits')
        check(all(earlier[int(i)-1] == groups[int(i)-1] for i in name), 'changed price')
        offset = target-source['target']
        file = old/f"3-{name}-{cap}{'-'+code if code else ''}.json"
        bounds = Counter()
        for (c, a, b, p), v in packed(file).items():
            check(0 <= p <= cap, 'unexpected predecessor price')
            for j in range(c, c+offset+1):
                bounds[j, p] += v
        expenses[0, name, cap] = bounds
    result = list(before)
    for s, base in enumerate(before[:11]):
        value, terms = solve(expenses, target, s, base)
        verify(expenses, target, s, base, (value, terms))
        label = ' '.join('/'.join(map(str, term)) for term in terms)
        ledger.append((target+s, len(vectors(s)), base, value, label or '-'))
        result[s] = value
    return result
