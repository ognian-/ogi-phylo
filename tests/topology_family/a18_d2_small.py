#!/usr/bin/env python3
"""Independent rooted recurrence, literal binary trees and conditioned split controls."""
from collections import Counter
from functools import cache
from itertools import combinations
from math import comb

from a16_d2_small import all_trees
from a18_d2 import histogram, largest, trees
from optimal import check


@cache
def rooted(a, b):
    # Number each leaf of each color independently. Orient both children,
    # then forget orientation, keeping the Fitch root set.
    if min(a, b) == 0:
        return {(0, 1 if a else 2): trees(a+b)}
    result = Counter()
    for x in range(a+1):
        for y in range(b+1):
            if x+y in (0, a+b):
                continue
            weight = comb(a, x)*comb(b, y)
            for (p, s), m in rooted(x, y).items():
                for (q, t), h in rooted(a-x, b-y).items():
                    result[p+q+(not s & t), (s & t) or (s | t)] += weight*m*h
    check(all(v % 2 == 0 for v in result.values()), "odd ordered-child count")
    return {k: v//2 for k, v in result.items()}


def recurrence():
    cases = 0
    for n in range(3, 29):
        for a in range(1, n):
            b = n-a
            # One distinguished external leaf of color B.
            totals = Counter()
            for (p, mask), freq in rooted(a, b-1).items():
                totals[p+(not mask & 2)] += freq
            for k in range(1, min(a, b)+1):
                check(histogram(a, b, k) == totals[k], "incorrect histogram")
                cases += 1
            check(sum(totals.values()) == trees(n-1), "rooted count mismatch")
    print("verified", cases, "histogram coefficients by rooted recursion through 28 anchors")


def literal():
    # 10 anchors, 5 of each color, with the final B distinguished.
    # Record the full histogram and all resolutions of a fixed family
    # of one or more split obligations. At least one example must give
    # a strictly tighter conditional low bound than the old mass cap.
    a = b = 5
    n = a+b
    pool = (3, 7, 12, 31, 33, 63, 96, 224, 240, 384, 480)
    totals, present = Counter(), Counter()

    def walk(t, address):
        if isinstance(t, int):
            return 0, (1 if t < a else 2), 1 << t
        p, x, s = walk(t[0], address)
        q, y, v = walk(t[1], address)
        address.add(s | v)
        return p+q+(not x & y), (x & y) or (x | y), s | v

    for t in all_trees((1 << (n-1))-1, set()):
        address = set()
        p, mask, _ = walk(t, address)
        cost = p+(not mask & 2)
        totals[cost] += 1
        if cost <= 3:
            chosen = sorted(address.intersection(pool))
            for k in range(1, min(4, len(chosen))+1):
                present.update(combinations(chosen, k))
    check(totals == Counter({i: histogram(a, b, i) for i in range(1, a+1)}), "literal count")
    strict = 0
    for cuts, count in present.items():
        limit = largest(n, len(cuts), a, b)
        check(count <= limit <= trees(n-1-len(cuts)), "conditioned count")
        strict += limit < trees(n-1-len(cuts))
    check(strict > 0, "missing strict improvement")
    print("verified", sum(totals.values()), "literal trees,", len(present),
          "conditional events,", strict, "strict improvements")


if __name__ == "__main__":
    recurrence()
    literal()
