"""Small independent checks using explicit displays and signed inclusion-exclusion."""

from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from math import prod


def enumerate_at(g, v, limit=5000):
    """Count routes by their set of proper nontrivial clades."""

    @cache
    def displays(node):
        rows = g.slots[node]
        choices = []
        for children in rows.values():
            choices.append([t for c in children for t in displays(c)])
        assert prod(map(len, choices)) <= limit
        mask = g.cover[node]
        here = frozenset([mask]) if rows and mask != g.cover[g.root] else frozenset()
        return [here.union(*children) for children in product(*choices)]

    return Counter(displays(v))


def explicit(g):
    counts = enumerate_at(g, g.root)
    routes = Counter()
    shapes = Counter()
    for tree, n in counts.items():
        shapes.update(tree)
        routes.update(dict.fromkeys(tree, n))
    return (len(counts), shapes), (counts.total(), routes)


def inclusion_exclusion(g):
    """Count intersections of products top down. Suitable for narrow unions.

    A requirement is an intersection of clauses, each a union of possible
    physical nodes. Expand the clauses only within a common partition, where
    intersections factor by child slot. Negative coefficients are intentional.
    """

    @cache
    def by_partition(clause):
        groups = defaultdict(set)
        for v in clause:
            groups[tuple(g.slots[v])].add(v)
        return groups

    @cache
    def indicator(clause):
        assert len(clause) <= 12
        return [
            (frozenset(s), 1 if n % 2 else -1)
            for n in range(1, len(clause) + 1)
            for s in combinations(clause, n)
        ]

    @cache
    def expansion(requirement):
        grouped = [by_partition(c) for c in requirement]
        common = set.intersection(*(set(m) for m in grouped))
        terms = {}
        for parts in common:
            poly = {frozenset(): 1}
            for group in grouped:
                acc = Counter()
                for subset, sign in indicator(frozenset(group[parts])):
                    for old, weight in poly.items():
                        acc[old | subset] += sign * weight
                poly = {k: w for k, w in acc.items() if w}
            for boxes, weight in poly.items():
                children = tuple(frozenset(frozenset(g.slots[v][p]) for v in boxes) for p in parts)
                terms[children] = terms.get(children, 0) + weight
        return [(children, w) for children, w in terms.items() if w]

    order = []

    @cache
    def count(req):
        value = sum(w * prod(count(c) for c in children) for children, w in expansion(req))
        assert value >= 0
        order.append(req)
        return value

    (roots,) = g.slots[g.root].values()
    start = frozenset([frozenset(roots)])
    total = count(start)
    # Propagate signed outside multipliers in the reverse dependency order.
    outer = Counter({start: 1})
    marks = Counter()
    for req in reversed(order):
        if not outer[req] or not count(req):
            continue
        v = next(iter(next(iter(req))))
        if g.slots[v] and g.cover[v] != g.cover[g.root]:
            marks[g.cover[v]] += outer[req] * count(req)
        for children, w in expansion(req):
            term = outer[req] * w * prod(count(c) for c in children)
            if term:
                for c in children:
                    outer[c] += term // count(c)
    assert all(0 <= v <= total for v in marks.values())
    for func in (by_partition, indicator, expansion, count):
        func.cache_clear()
    return total, +marks


def physical_routes(g):
    """Check all route marginals by propagating normalized incoming counts."""
    inside = {}
    totals = {}
    for v, rows in g.slots.items():
        terms = [sum(inside[c] for c in children) for children in rows.values()]
        totals[v] = terms
        inside[v] = prod(terms)
    full = inside[g.root]
    visit = Counter({g.root: full})
    marks = Counter()
    for v in reversed(g.slots):
        if g.slots[v] and g.cover[v] != g.cover[g.root]:
            marks[g.cover[v]] += visit[v]
        for children, total in zip(g.slots[v].values(), totals[v], strict=True):
            multiple, rem = divmod(visit[v], total)
            assert rem == 0
            for c in children:
                visit[c] += multiple * inside[c]
    assert all(visit[v] == full for v in g.slots if not g.slots[v])
    return full, marks
