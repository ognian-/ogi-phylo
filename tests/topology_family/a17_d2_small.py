#!/usr/bin/env python3
"""Compare the event-cover estimate to literal trees, including nested obligations."""
from collections import Counter
from functools import partial
from itertools import product
from random import Random

from a16_d2_small import all_trees, audit, panel as dominance_panel, score, step
from a17_d2 import cover, d
from a17_d2_spectrum import split, two
from optimal import check


def clades(t):
    if isinstance(t, int):
        return {1 << t}
    a, b = map(clades, t)
    return a | b | {max(a) | max(b)}


def pack(mask):
    return sum(c << (4*j) for j, c in enumerate(reversed(mask)))


def panel(rng, index):
    n = 6
    full = (1 << n)-1
    req = [{full}, {full, 3}, {full, 7}, {full, 15, 3}][index % 4]
    bans = [{5}, {6, 24}, {9, 20, 34}][index % 3]
    shapes = [t for t in all_trees(full, bans) if req <= clades(t)]
    markers = sorted(x for x in clades(rng.choice(shapes)) if x.bit_count() > 1 and x < full)
    markers += [markers[0], min(bans), 12, 21]
    d.cols = range(len(markers))
    values = []
    for i in range(n+1):
        m = tuple(1 if x >> i & 1 else 2 for x in markers)
        alternatives = {(0, m): rng.randint(1, 4)}
        if i in (0, n):
            new = m[:-2] + (3, rng.choice((3, 4, 5)))
            alternatives[rng.randrange(2), new] = rng.randint(1, 4)
        values.append(alternatives)
    local = {1 << i: {(p, pack(x)): w for (p, x), w in u.items()} for i, u in enumerate(values[:-1])}
    outside = [(p, pack(x), w) for (p, x), w in values[-1].items()]
    hist = Counter()
    for assignment in product(*[u.items() for u in values]):
        (p, x), weight = assignment[-1]
        rows = []
        for v, w in assignment[:-1]:
            rows.append(v)
            weight *= w
        for t in shapes:
            q, y = score(t, rows)
            hist[p + q + step(x, y)[0]] += weight
    prior = sum(hist.values())
    tight = 0
    for target in range(min(hist)-1, max(hist)+1):
        spectrum = []
        info = cover(0, d.parts(n, req), bans, full, local, outside, prior, target,
                     lambda *x: spectrum.append(split(*x)[0]) if x[-1] > 0 else None)
        actual = sum(v for k, v in hist.items() if k <= target)
        check(actual <= info[-1] <= prior, "unsound event count")
        check(all(value >= actual for value in spectrum), "unsound induced split count")
        tight += actual > 0 and info[-1] < prior
    return tight


def tied_replacement():
    # The required cherry is either A at cost zero, or A|C at cost one.
    # The remaining terminal A|C and the exterior C induce C. Both cherry
    # rows must survive. Counting letters exclusive to the cheaper row
    # would drop the second and report just one of the two ties.
    audit.charts, audit.moments = [], []
    rows = [{(0, 1): 1, (0, 2): 1}, {(0, 1): 1}, {(0, 3): 1}]
    shared = {}
    for domain in ("fresh", "reused"):
        audit.restricted(domain, {3, 7}, set(), rows, {0: (493, 2, 1)}, dominance=True, shared=shared)
        check(audit.charts[-1][-2:] == [494, 2], "lost a one-unit tie")
        check(audit.moments[-1][-6:] == [1, 0, 0, 1, 0, 0], "missing accepted context")
    check(audit.charts[0][1:] == audit.charts[1][1:], "reused chart changed result")


if __name__ == "__main__":
    tied_replacement()
    for n in range(3, 8):
        for a in range(1, n):
            rows = [(0, (1 if i < a else 2,)) for i in range(n)]
            low = 0
            for t in all_trees((1 << n)-1, set()):
                cost, x = score(t, rows)
                low += cost + int(not x[0] & 2) <= 2
            check(low <= two(a, n-a+1), "missed a two-change explanation")
    rng = Random(107)
    tally = sum(panel(rng, i) for i in range(24))
    check(tally > 0, "no nonempty control tightened")
    print("verified 24 literal panels, tightened", tally, "nonempty comparisons")
    audit.restricted = partial(audit.restricted, dominance=True)
    alternatives = sum(dominance_panel(rng, i) for i in range(24))
    print("verified strict substitutions on", alternatives, "literal alternatives")
