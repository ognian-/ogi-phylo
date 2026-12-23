"""Finite-menu blockers, inclusion minimal with named multiplicity."""
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import product
from math import prod

from a15_founder import check
from t18_policy import CAP, viable
from t25_response_scale import blocks, chart

EMPTY = frozenset()


def antichain(xs):
    kept = []
    for x in sorted(set(xs), key=lambda v: (v.bit_count(), v)):
        if not any((old & x) == old for old in kept):
            kept.append(x)
    return kept


def lowbits(mask):
    while mask:
        yield mask & -mask
        mask &= mask-1


def dual(rows):
    """Incremental minimal transversals, with no width cutoff."""
    live = [0]
    for row in antichain(rows):
        candidates = set()
        for x in live:
            if x & row:
                candidates.add(x)
            else:
                candidates.update(x | bit for bit in lowbits(row))
        live = antichain(candidates)
    return live


def projection(arcs, holes, root, size):
    """Pin one feasible profile at each independent child outlet."""
    partial = defaultdict(set)
    leaf = (EMPTY,)

    def options(m, profile):
        if m in holes:
            return leaf if holes[m] == profile else ()
        return leaf if m.bit_count() == 1 else partial[m, profile]

    for m, z, a, x, b, y in sorted(arcs):
        split = (m, (a, b))
        dest = partial[m, z]
        for l, r in product(options(a, x), options(b, y)):
            dest.add(l | r | {split})
    answer = sorted((t for (m, _), trees in partial.items() if m == root for t in trees),
                    key=sorted)
    check(len(answer) == len(set(answer)) == size, "incorrect local language projection")
    return answer


@dataclass
class Factor:
    root: int
    mass: int
    classes: dict
    edges: list
    minimal: list

    def labels(self, mask):
        return [self.classes[x][1] for x in lowbits(mask)]

    def named(self):
        for mask in self.minimal:
            for rules in product(*self.labels(mask)):
                yield tuple(sorted(rules))

    def multiplicity(self):
        return sum(prod(map(len, self.labels(mask))) for mask in self.minimal)


def factor(root, winners):
    n = len(winners)
    incidence = defaultdict(int)
    for i, t in enumerate(winners):
        for rule in t:
            incidence[rule] |= 1 << i
    by = defaultdict(list)
    for r, code in incidence.items():
        if code.bit_count() != n:
            by[code].append(r)
    types = {1 << j: (c, sorted(by[c])) for j, c in enumerate(sorted(by))}
    edges = [sum(x for x, (c, _) in types.items() if c >> i & 1) for i in range(n)]
    check(len(antichain(edges)) == n, "local named language lost")
    minimal = dual(edges)
    check(sorted(dual(minimal)) == sorted(edges), "transversal involution")
    for s in minimal:
        check(s.bit_count() >= 2 and all(s & e for e in edges) and
              all(any(s & e == x for e in edges) for x in lowbits(s)), "no private winner")
    return Factor(root, n, types, edges, minimal)


def census(e, menu):
    """Independently recover every Cartesian cut at the current price."""
    full = viable(e, menu)
    t = chart(e, full)
    cuts = set(t.mass)
    parent = {m: min(p for p in cuts if m != p and m & p == m)
              for m in cuts if m != e.full}
    size, arcs = blocks(e, t, cuts, parent)
    outlets = defaultdict(dict)
    for m, p in parent.items():
        outlets[p][m] = min(r[1] for r in arcs[m] if r[0] == m)
    factors = []
    for m in sorted(cuts):
        if size[m] > 1:
            factors.append(factor(m, projection(arcs[m], outlets[m], m, size[m])))
    labels = sorted(b for f in factors for b in f.named())
    check(len(labels) == len(set(labels)) == sum(f.multiplicity() for f in factors)
          and prod(f.mass for f in factors) == t.count, "named factor multiplicity")
    return t.price, t.count, factors, labels


class Avoid:
    """Python control. Rebuild all affected profiles, including losing products."""
    def __init__(self, e, menu):
        self.e = e
        self.rules = defaultdict(list)
        self.parents = defaultdict(set)
        self.dp = {m: {x.profile: (0, 1)} for m, x in e.tips.items()}
        for rule in sorted(viable(e, menu)):
            m, (a, b) = rule
            self.rules[m].append(rule)
            self.parents[a].add(m)
            self.parents[b].add(m)
        self.pairs = 0
        for m in self.rules:
            self.dp[m] = self.node(m, EMPTY, self.dp)
        check(self.pairs <= CAP, "baseline budget")
        self.base = self.best(self.dp[e.full])
        self.cost = self.pairs

    def node(self, m, banned, dp):
        row = {}
        for rule in self.rules[m]:
            if rule in banned:
                continue
            _, (a, b) = rule
            left, right = dp.get(a, self.dp[a]), dp.get(b, self.dp[b])
            self.pairs += len(left)*len(right)
            if not right:
                continue
            for x, (p, n) in left.items():
                for y, (q, k) in right.items():
                    z, d = self.e.fitch.join(x, y)
                    v = p+q+d
                    if z not in row or v < row[z][0]:
                        row[z] = v, n*k
                    elif v == row[z][0]:
                        row[z] = v, row[z][1]+n*k
        return row

    def best(self, states):
        if not states:
            return None, 0
        roots = [(p+self.e.fitch.join(x, self.e.fitch.leaves[0])[1], n)
                 for x, (p, n) in states.items()]
        best = min(p for p, n in roots)
        return best, sum(n for p, n in roots if p == best)

    def quote(self, rules):
        dirty = {m for m, _ in rules if m in self.rules}
        if not dirty:
            return 0, self.base[1]
        stack = list(dirty)
        while stack:
            for m in self.parents[stack.pop()]:
                if m not in dirty:
                    dirty.add(m)
                    stack.append(m)
        dp = {}
        start = self.pairs
        for m in sorted(dirty):
            dp[m] = self.node(m, rules, dp)
        check(self.pairs-start <= CAP, "counterfactual budget")
        price, count = self.best(dp[self.e.full])
        return ("inf" if price is None else price-self.base[0]), count
