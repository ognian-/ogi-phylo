#!/usr/bin/env python3
"""Literal trees test the signed transform, dual graph alternatives and deletion inference."""
from collections import Counter
from itertools import combinations
from random import Random

from a16_d2_small import all_trees
from a19_d2 import check, search, spanning
from a19_d2_adaptive import plans
from a19_d2_signed import solve
from pairs import crosses


def literal(t, left, right, cuts):
    if isinstance(t, int):
        bit = 1 << t
        return 0, (1 if bit & left else 2 if bit & right else 3), bit
    p, x, a = literal(t[0], left, right, cuts)
    q, y, b = literal(t[1], left, right, cuts)
    cuts.add(a | b)
    return p+q+(not x & y), (x & y) or (x | y), a | b


def check_graph():
    # A two-site square has four spanning trees. The reference is
    # (1,1). The duplicated (2,1) and (1,2) tips must retain their names.
    cols = [[1, 2, 2, 2, 1, 1], [1, 1, 1, 2, 2, 2]]
    options = spanning(cols, {1: 1, 2: 1}, [1, 2])
    check(len(options) == 4, "incomplete tight alternatives")
    check(Counter(extra for cuts, extra in options) == {(0, 1): 2, (1, 0): 2}, "incorrect charges")
    check(not any(all(v >= 1 for v in ex) for cuts, ex in options), "impossible joint excess")
    check(all(all(bool(x & 1) == bool(x & 2) and bool(x & 8) == bool(x & 16) for x in cuts)
              for cuts, ex in options), "separated identical projections")


def example(rng, trial):
    n = 7
    full = (1 << n)-1
    choices = [x for x in range(full) if x.bit_count() >= 2]
    events = {x: rng.randrange(1, 4) for x in rng.sample(choices, 10)}
    target = rng.randrange(1, 7)
    must = set()
    for _ in range(trial % 4):
        options = [x for x in choices if not any(crosses(x, c) for c in must)]
        must.add(rng.choice(options))
    left = rng.randrange(1, 1 << (n+1))
    right = (1 << (n+1))-1 ^ left
    if trial % 3 == 0:
        left &= ~rng.randrange(1 << (n+1))
    if trial % 6 == 0:
        left = right = 0
    ext = 1 if left >> n else 2 if right >> n else 3
    distribution = Counter()
    by_score = Counter()
    best, omitted, included = 0, Counter(), Counter()
    total = overlaps = 0
    for t in all_trees(full, set()):
        cuts = set()
        p, state, _ = literal(t, left, right, cuts)
        selected = events.keys() & cuts
        credit = sum(events[x] for x in selected)
        best = max(best, credit)
        for x in events:
            table = included if x in selected else omitted
            table[x] = max(table[x], credit)
        if must <= cuts and p+(not state & ext) <= 3:
            distribution[min(target, credit)] += 1
            by_score[min(target, credit), p+(not state & ext)] += 1
            if credit >= target and any(credit-events[x] >= target for x in selected):
                overlaps += 1
        total += 1
    computed = solve([1 << j for j in range(n)], events, (left, right), target, must)
    check(computed == distribution, "signed transform disagrees with literal trees")
    signed = solve([1 << j for j in range(n)], events, (left, right), target, must, separate=True)
    check(signed == by_score, "wrong score partition")
    maximum, tests = search({full: events})
    check(maximum == best and all(omitted[x] == low and included[x] == high for x, w, low, high in tests),
          "incorrect inclusion or omission maximum")
    return total, overlaps



def adaptive_example():
    n = 7
    full = (1 << n)-1
    marks = [15, 60, 67, 67, 3]
    target = 2
    probes = [(j, 0, [x]) for j, x in enumerate(marks, 1)]
    row = dict(parts=[(full, [1 << j for j in range(n)])], factor=1,
               target=target, events=[(full, list(Counter(marks).items()))], probes=probes)
    stages = []
    current = target
    for j, group in enumerate(([1], [2], [3, 4], []), 1):
        site = group[0] if group else 0
        left = marks[site-1] if site else 0
        mark = [full, left, full*2+1 ^ left] if site else [0, 0, 0]
        stages.append(dict(row=[1, j, site, current], remove=group, mark=mark))
        current += 2*len(group)
    choices = plans(row, dict(stages=stages), {}, expected=3, trace=False)
    passing = 0
    for tree in all_trees(full, set()):
        cost = 0
        for left in marks:
            cuts = set()
            p, state, _ = literal(tree, left, (2*full+1) ^ left, cuts)
            score = p+(not state & 2)
            check((score == 1) == (left in cuts), "invalid marked panel")
            cost += score
        passing += cost <= 2*len(marks)-target
    check(0 < passing <= min(choices)[0] < max(choices)[0], "invalid adaptive upper")
    print("verified", len(choices), "schedules covering", passing, "literal trees, best", *min(choices))


if __name__ == "__main__":
    check_graph()
    adaptive_example()
    rng = Random(493)
    totals, repeated = zip(*(example(rng, j) for j in range(24)))
    check(sum(repeated), "no repeated explanations")
    print("verified four graph alternatives and 24 literal panels,", sum(totals), "trees,",
          sum(repeated), "trees with multiple certificates counted once")
