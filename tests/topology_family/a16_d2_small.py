#!/usr/bin/env python3
"""Check the restricted-chart oracle against literal four-child refinements."""
from collections import Counter
import contextlib
import io
from itertools import product
from math import prod
from random import Random

import a16_d2 as audit
from optimal import check


def all_trees(mask, bans):
    if mask in bans:
        return
    if mask.bit_count() == 1:
        yield mask.bit_length()-1
        return
    s = (mask-1) & mask
    while s > mask ^ s:
        for x in all_trees(s, bans):
            for y in all_trees(s ^ mask, bans):
                yield x, y
        s = (s-1) & mask


def step(a, b):
    cost = sum(x & y == 0 for x, y in zip(a, b))
    return cost, tuple((x & y) or (x | y) for x, y in zip(a, b))


def score(t, rows):
    if isinstance(t, int):
        return rows[t]
    p, x = score(t[0], rows)
    q, y = score(t[1], rows)
    d, z = step(x, y)
    return p+q+d, z


def panel(rng, trial):
    def draw():
        return rng.randrange(3), tuple(rng.choice((1, 2, 3, 4, 5, 6, 8, 10)) for _ in range(3))

    def menu(count):
        result = {}
        while len(result) < count:
            result[draw()] = rng.randrange(1, 20)
        return result

    def pack(row):
        return sum(x << (4*j) for j, x in enumerate(reversed(row)))

    units = [menu(i) for i in [3, 3, 2, 2]]
    winners = [(493+a, m, c) for (a, m), c in menu(3).items()]
    bans = [set(), {3}, {5, 6}, {9, 10, 12, 14}][trial % 4]
    audit.charts, audit.moments = [], []
    with contextlib.redirect_stdout(io.StringIO()):
        audit.restricted("tiny", {15}, bans,
                         [{(a, pack(m)): c for (a, m), c in u.items()} for u in units],
                         {i: (a, pack(m), c) for i, (a, m, c) in enumerate(winners)})
    hist = [Counter() for _ in winners]
    prices = {}
    groups = []
    for tree in all_trees(15, bans):
        for choices in product(*[range(len(u)) for u in units]):
            actual = tuple(list(u)[k] for u, k in zip(units, choices))
            p, x = score(tree, actual)
            mass = prod(u[q] for u, q in zip(units, actual))
            for i, (a, m, c) in enumerate(winners):
                v = p+a+step(x, m)[0]
                hist[i][v] += c*mass
                prices[tree, choices, i] = v
                groups.append((tree, choices, i, v, c*mass))
    for chart, totals in zip(audit.charts, hist, strict=True):
        check(chart[-2:] == [min(totals), totals[min(totals)]], "exterior count mismatch")
    best = min(prices.values())
    hits, loss, square = Counter(), Counter(), Counter()
    for tree, choices, i, v, count in groups:
        if v != best:
            continue
        for slot, x in enumerate(choices):
            weight = count // list(units[slot].values())[x]
            hits[slot, x] += weight
            for y in range(len(units[slot])):
                changed = choices[:slot]+(y,)+choices[slot+1:]
                gap = prices[tree, changed, i]-best
                loss[slot, x, y] += weight*gap
                square[slot, x, y] += weight*gap*gap
    for _, _, slot, x, y, _, _, *remaining in audit.moments:
        reference = [hits[slot, x], loss[slot, x, y], square[slot, x, y],
                     hits[slot, y], loss[slot, y, x], square[slot, y, x]]
        check(reference == remaining, "directed context moment mismatch")
    return len(prices)


if __name__ == "__main__":
    rng = Random(107)
    print("verified 64 literal panels,", sum(panel(rng, j) for j in range(64)), "coherent alternatives")
