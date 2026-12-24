"""Small d10 projections. A test of realizability, never a population deduction."""
from argparse import ArgumentParser
from collections import defaultdict, Counter
from functools import lru_cache
from itertools import combinations, product
from pathlib import Path

from a19_repack import check, crosses, forests, records, projection, tree_count, pin, masks
from a19_repack_rows import parse_terms, terms
from a28_reprice import Results, key
from a31_frontier import BASE, model

ANCHORS = ((367, 496), (367, 575), (367, 496, 575))
HEAD = 'source rank wave box piece path'
GRID = HEAD+' tight_pairs positive_pairs anchors disconnected positive_triples refused forced conflict core'
CORE = HEAD+' sites excess cells trees matching signs supports forced clades'
TEST = 'sites reference cells edges trees matching excess'
PROJECTION = HEAD+' sites left right joined profiles terms rhs allocation'


def pairs(bank):
    answer = {}
    for i, j in combinations(bank.copies, 2):
        a, b = bank.patterns[i], bank.patterns[j]
        cells = tuple(x&y for x in a for y in b if x&y)
        # Each component stores all row/column masks incident to its edges.
        parts = []
        for u in cells:
            vertex = u
            for z in a+b:
                if z&u:
                    vertex |= z
            for old in parts.copy():
                if old&vertex:
                    parts.remove(old)
                    vertex |= old
            parts.append(vertex)
        excess = len(cells)+len(parts)-2-bank.proof.floor[i]-bank.proof.floor[j]
        check(excess >= 0, 'bad grid floor')
        answer[i, j] = cells, len(parts), excess
    return answer


def triples(bank, pool):
    """Only triples containing at least one pair with a nonzero grid excess."""
    p = bank.patterns
    for (i, j), (cells, c, excess) in pool.items():
        for k in bank.copies:
            if k <= j or not (excess or pool[i, k][2] or pool[j, k][2]):
                continue
            distinct = sum(bool(x&y) for x in cells for y in p[k])
            h = distinct+2-len(p[i])-len(p[j])-len(p[k])
            if h >= 3:
                yield (i, j, k), h


def span(bank, sites):
    """Enumerate all observed Hamming spanning trees, retaining the score split."""
    values = bank.proof.values(sites)
    tips = len(values)-1
    cells = sorted(set(values))
    index = {x:i for i, x in enumerate(cells)}
    edges = [(i, j) for i, j in combinations(range(len(cells)), 2)
             if sum(u != v for u, v in zip(cells[i], cells[j], strict=True)) == 1]
    root = index[values[0]]
    members = [0]*len(cells)
    for i, x in enumerate(values[1:]):
        members[index[x]] |= 1<<i
    reach = {root}
    while True:
        t = reach | {x for i, j in edges if i in reach or j in reach for x in (i, j)}
        if t == reach:
            break
        reach = t
    if len(reach) != len(cells):
        return 0, len(edges), {}
    n = 1 if len(cells) == 1 else tree_count(len(cells), edges)
    if n > 5000:
        return n, len(edges), None
    supports = defaultdict(list)
    for es in forests(len(cells), edges):
        paid = tuple(sum(cells[i][k] != cells[j][k] for i, j in es)-bank.proof.floor[s]
                     for k, s in enumerate(sites))
        links = [[] for _ in cells]
        for x, y in es:
            links[x].append(y)
            links[y].append(x)
        clades = set()

        def visit(x, parent):
            v = members[x]
            for y in links[x]:
                if y != parent:
                    v |= visit(y, x)
            if x != root and 1 < v.bit_count() < tips:
                clades.add(v)
            return v

        check(visit(root, None) == (1<<tips)-1, 'lost tips')
        supports[paid].append(frozenset(clades))
    check(n == sum(map(len, supports.values())), 'missing spanning trees')
    return n, len(edges), supports


def validate(bank, sites, result):
    """Rebuild the mark supports by edge deletion rather than subtree unions."""
    trees, edges, support = result
    values = bank.proof.values(sites)
    if len(set(values)) == 1:
        check(result == (1, 0, {(0,)*len(sites):[frozenset()]}), 'wrong constant case')
        return
    _, m, _, n, _, opts = projection(values, len(values)-1, 5000, allow_disconnected=True)
    check(support is not None and (trees, edges) == (n, m)
          and {v for pool in support.values() for v in pool} == set(opts), 'different projections')


def compatible(need, option):
    return not any(crosses(u, v) for u in option for v in need)


def closure(families):
    forced = frozenset()
    while True:
        old = forced
        for options in families.values():
            legal = [o for o in options if compatible(forced, o)]
            if not legal:
                return None
            forced |= frozenset.intersection(*legal)
        if old == forced:
            return forced


def obstruction(families):
    """Shrink a failure, then independently reject the Cartesian support join."""
    failure = dict(families)
    for k in families:
        smaller = {s: opts for s, opts in failure.items() if s != k}
        if closure(smaller) is None:
            failure = smaller
    pool = sorted(failure.values(), key=len)

    def visit(i, fixed):
        if i == len(pool):
            return True
        return any(visit(i+1, fixed|o) for o in pool[i] if compatible(fixed, o))

    check(not visit(0, frozenset()), 'admissible support tuple')
    return failure


def tags(items):
    return ','.join(map(str, items)) or '-'


def join_price(core, cache, domain, target):
    """Lift a separating inequality valid on the doubly tight face.

    Both projections must charge the same excess at every shared site.
    For the first implementation use only two triples and a short search
    for nonnegative integer coefficients. A miss issues no inequality.
    """
    if len(core) != 2:
        return '-', 0, 0, 0, 0, '-', '-', '-'
    counts = Counter(i for triple in core for i in triple)
    sites = sorted(counts)
    supports = []
    for group in core:
        pool = cache(group)[2]
        pairs = [(dict(zip(group, costs, strict=True)), marks) for costs, options in pool.items()
                 for marks in options if not marks&domain.ban and compatible(domain.need, marks)]
        supports.append(pairs)
    joined = 0
    profiles = set()
    for (a, u), (b, v) in product(*supports):
        if all(a[i] == b[i] for i in a.keys()&b.keys()) and compatible(u, v):
            joined += 1
            assignment = a|b
            profiles.add(tuple(assignment[i] for i in sites))
    summary = tags(sites), *map(len, supports), joined, len(profiles)
    goal = tuple(target[i] for i in sites)
    total = sum(counts[i]*target[i] for i in sites)
    check(goal not in profiles, 'recovered forbidden score vector')

    def dot(u, v):
        return sum(x*y for x, y in zip(u, v, strict=True))

    for w in sorted(product(range(4), repeat=len(sites)), key=lambda a:(sum(a), a)):
        k = dot(w, goal)+1
        if all(dot(w, profile) >= k for profile in profiles):
            price = {i:k*counts[i]+x for i, x in zip(sites, w, strict=True)}
            rhs = k*(total+1)
            check(dot(price.values(), goal) == rhs-1 and
                  all(dot(price.values(), profile) >= rhs for profile in profiles),
                  'invalid face lift')
            return *summary, terms(price), rhs, rhs-1
    return *summary, '-', '-', '-'


def run(out, data, replay):
    s = model(data)
    bank = s.b
    pool = pairs(bank)
    tt = list(triples(bank, pool))
    cache = lru_cache(None)(lambda a: span(bank, a))
    head = Results(out/'d10-grid.tsv', GRID, replay)
    prices = Results(out/'d10-projected.tsv', PROJECTION, replay)
    detail = Results(out/'d10-cores.tsv', CORE, replay)
    control = Results(out/'d10-supports.tsv', TEST, replay)
    for group in ANCHORS:
        result = cache(group)
        validate(bank, group, result)
        n, m, supports = result
        target = (1,)*len(group)
        values = bank.proof.values(group)
        control.add((tags(group), tags(values[0]), len(set(values)), m, n,
                     len(supports[target]), tags(target)))
    control.finish()
    historical = data/BASE/'frontier/points.tsv'
    pin(historical, '2ee78a679fca5d238e12cb91f77a3af96e2ce23886ebb3b3f7fc76076a1db918')
    for src, path in (('U30', historical), ('main', out/'front/points.tsv'),
                      ('extension', out/'extension/points.tsv'), ('follow', out/'follow/points.tsv')):
        for row in records(path):
            n, wave = int(row['rank']), int(row['wave'])
            if src == 'U30' and (n, wave, row['arm']) not in ((1451, 0, 'seed'), (502, 4, 'carry')):
                continue
            s.setup(n)
            check(s.k == key(row), 'wrong terminal')
            ticket = src, n, wave, *s.k
            x = parse_terms(row['vector'])
            t = {i:x.get(j, 0) for j, i in enumerate(bank.copies)}
            tight = [(i, j, cc) for (i, j), (_, cc, h) in pool.items() if t[i]+t[j] == h]
            both = [(i, j, cc) for i, j, cc in tight if min(t[i], t[j]) > 0]
            eligible = [a for a, h in tt if sum(t[i] for i in a) == h and all(t[i] for i in a)]
            live = {}
            for group in eligible:
                _, _, supports = cache(group)
                if supports is None:
                    continue
                target = tuple(t[i] for i in group)
                opts = supports.get(target, [])
                live[group] = set(o for o in opts if not o&s.c.ban and compatible(s.c.need, o))
            forced = closure(live)
            core = obstruction(live) if forced is None else {}
            for group, opts in core.items():
                target = tuple(t[i] for i in group)
                result = cache(group)
                validate(bank, group, result)
                count, m, supports = result
                matching = supports.get(target, [])
                fixed = frozenset.intersection(*opts) if opts else frozenset()
                raw = sorted(masks(o) for o in opts)
                detail.add((*ticket, tags(group), tags(target), len(set(bank.proof.values(group))),
                            count, len(matching), sum(o in opts for o in matching), len(opts),
                            masks(fixed), '|'.join(raw) or '-'))
            if core:
                prices.add((*ticket, *join_price(core, cache, s.c, t)))
            anchors = int([(i, j) for i, j, cc in both] == list(ANCHORS[:2]) and ANCHORS[2] in eligible)
            head.add((*ticket, len(tight), len(both), anchors, sum(c > 1 for i, j, c in both), len(eligible),
                      len(eligible)-len(live), '-' if forced is None else len(forced-s.c.need),
                      int(forced is None), len(core)))
    detail.finish()
    head.finish()
    prices.finish()
    print('positive triple candidates', len(tt), 'distinct projections examined', cache.cache_info().currsize)


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('--check', action='store_true')
    a = cli.parse_args()
    run(a.out, a.data, a.check)
