"""Exact counts of large intersections of required and forbidden clades.

At each multifurcation, inclusion-exclusion groups selected bans by their
maximal elements. Those elements are disjoint. A block covering k immediate
children contributes its negative interior count at degree k-1. The weight
already accounts for selections strictly inside it. Evaluate the resulting
polynomial against rooted double factorials at the remaining arities.
"""

from collections import Counter, defaultdict
from functools import lru_cache
from math import prod
from independent import hierarchy
from optimal import check
from joint import resolutions


# Keep each child represented by its least original tip so that nearby
# hierarchies often share subproblems. Both the mask and its interior
# weight identify a vertex. Extending the graph cannot change old induced
# subgraphs since their selection bitsets exclude all new vertices.
events, edges, identifiers = [], [], {}


def event(mask, weight):
    key = mask, weight
    if key not in identifiers:
        bit = 1 << len(events)
        identifiers[key] = bit
        neighbors = bit
        for j, (other, _) in enumerate(events):
            if mask & other:
                neighbors |= 1 << j
                edges[j] |= bit
        edges.append(neighbors)
        events.append(key)
    return identifiers[key]


@lru_cache(maxsize=16384)
def poly(selected):
    """Weighted independent sets of the induced intersection graph."""
    if not selected:
        return ((0, 1),)
    todo, seen, best, pivot = selected & -selected, 0, 0, 0
    while todo:
        bit = todo & -todo
        i = bit.bit_length() - 1
        neighbors = selected & edges[i]
        degree = neighbors.bit_count()
        if degree > best:
            best, pivot = degree, i
        seen |= bit
        todo = (todo | neighbors) & ~seen
    if seen != selected:
        terms = Counter()
        for i, a in poly(seen):
            for j, b in poly(selected ^ seen):
                terms[i + j] += a * b
    else:
        mask, weight = events[pivot]
        terms = Counter(dict(poly(selected ^ (1 << pivot))))
        for i, a in poly(selected & ~edges[pivot]):
            terms[i + mask.bit_count() - 1] -= weight * a
    return tuple((i, a) for i, a in terms.items() if a)


@lru_cache(maxsize=4096)
def remaining(n, bans):
    selected = 0
    for m in sorted(bans):
        inner = frozenset(x for x in bans if x != m and x & m == x)
        selected |= event(m, remaining(m.bit_count(), inner))
    return sum(a * resolutions(n - i) for i, a in poly(selected))


def residual(n, required, forbidden):
    """Count legal resolutions of a laminar hierarchy including the full root."""
    check((1 << n) - 1 in required, "missing root clade")
    if required & forbidden:
        return 0
    parts = hierarchy(n, sorted(required))
    banned = defaultdict(set)
    for m in forbidden:
        parent = min(x for x in required if x & m == m)
        if sum(x for x in parts[parent] if m & x) == m:
            units = sum(x & -x for x in parts[parent] if m & x)
            banned[parent].add(units)
    return prod(remaining(len(ch), frozenset(banned[m])) for m, ch in parts.items())
