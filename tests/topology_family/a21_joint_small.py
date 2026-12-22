#!/usr/bin/env python3
"""Literal signed two-mark control and a separate exhaustive multiset DP."""
from collections import Counter
from functools import cache
from itertools import product
from math import comb, prod
from a19_d2_small import all_trees, literal
from a20_d2 import geometry
from a21_joint import check, trees, pair, margins
from a21_joint_profiles import STATES, BITS, join, response, colors
from a21_joint_report import cover, penalty


@cache
def plain(code):
    digits = tuple((code >> 8*i) & 255 for i in range(6))
    if sum(digits) == 1:
        return {(digits.index(1), 0, 0): 1}
    out = Counter()
    for vs in product(*(range(d+1) for d in digits)):
        k = sum(i*b for i, b in zip(vs, BITS))
        if k == 0 or k == code:
            continue
        weight = prod(comb(x, y) for x, y in zip(digits, vs))
        for (a, i, j), v in plain(k).items():
            for (b, u, w), z in plain(code-k).items():
                m, s, t = join(STATES[a], STATES[b])
                out[STATES.index(m), i+u+s, j+w+t] += v*z*weight
    check(all(v%2 == 0 for v in out.values()), "odd ordered tree count")
    return {k: v//2 for k, v in out.items()}


def profiles():
    seen = 0
    for d in range(1, 9):
        for values in product(range(d+1), repeat=6):
            if sum(values) != d:
                continue
            code = sum(i*b for i, b in zip(values, BITS))
            base = plain(code)
            observed = {(m, i, j): v for m, i, j, v in response(code, 4, 4)}
            check(sum(base.values()) == trees(d) and base == observed, "wrong root count")
            seen += 1
    print("verified exact paired responses on", seen, "six-state multisets")


def fixture():
    n = 7
    full = (1 << n)-1
    ext = 2*full+1
    marks = [(7, ext ^ 71, [7, 71]), (56, ext ^ 56, [56]), (3, ext ^ 3, [3]),
           (12, ext ^ 12, [12]), (31, 96, [31, 96])]
    groups = [[1], [2], [3, 4], [5], [6]]
    sizes = list(map(len, groups))
    probes = [(s, 0, mark[2]) for group, mark in zip(groups, marks) for s in group]
    weights = Counter(x for s, m, cuts in probes for x in cuts)
    row = dict(parts=[(full, [1 << j for j in range(n)])], factor=1,
             target=1, events=[(full, list(weights.items()))], probes=probes)
    stages = [dict(remove=g, mark=[full, l, r]) for g, (l, r, _) in zip(groups, marks)]
    check(geometry(row, stages) == 8, "wrong incidence count")
    pool = Counter()
    nested = 0
    for tree in all_trees(full, set()):
        cuts = set()
        scores = []
        for l, r, opts in marks:
            cost, state, _ = literal(tree, l, r, cuts)
            outside = 1 if l >> n else 2 if r >> n else 3
            scores.append(cost+(not state & outside))
            check(not cuts.intersection(opts) or scores[-1] == 1, "inconsistent mark")
        c = sum(bool(cuts.intersection(opts)) for s, t, opts in probes)
        nested += 7 in cuts and 71 in cuts
        pool[c, *scores] += 1
    check(sum(pool.values()) == trees(n) and nested, "no nested case")
    exact = Counter()
    projected = [Counter() for x in marks]
    feasible = Counter()
    for (c, *s), v in pool.items():
        exact[c, *s[:2]] += v
        for tab, i in zip(projected, s):
            tab[c, i] += v
        if sum(m*penalty(i) for m, i in zip(sizes, s)) <= c-row['target']:
            feasible[c] += v
    observed, _ = pair(row, stages, len(probes))
    check(exact == observed, "literal signed pair histogram")
    for i, j in product(range(1, 5), repeat=2):
        clipped, _ = pair(row, stages, len(probes), i, j, prune=True)
        check(clipped == Counter({k: v for k, v in exact.items() if k[1] <= i and k[2] <= j}),
              "incorrect saturation pruning")
    check(projected == [tab for tab, w in margins(row, stages, 4)], "literal scalar histograms")
    clipped, _ = pair(row, stages, 2, 1, 2)
    truth = Counter()
    for (c, i, j), v in exact.items():
        if i <= 1 and j <= 2:
            truth[min(c, 2), i, j] += v
    check(clipped == truth, "wrong joint clipping")
    direct = joint = 0
    for c in range(row['target'], len(probes)+1):
        m = [[u[c, s] for s in range(1, 6)] for u in projected]
        p = {(i, j): v for (k, i, j), v in exact.items() if k == c}
        d, j, *_ = cover(m, p, c-row['target'], sizes, 3)
        check(feasible[c] <= j <= d, "invalid credit bound")
        direct += d
        joint += j
    check(joint == sum(feasible.values()) < direct, "missing paired gain")
    print("verified", trees(n), "trees,", nested, "nested,", sum(feasible.values()), "qualifying,",
          direct, "direct,", joint, "paired")
    try:
        colors(3, ((3, 12), (5, 10)))
    except ValueError:
        pass
    else:
        raise AssertionError("accepted out-of-domain pair")
    try:
        cover([[1]*5]*2, {(1, 1): 2}, 0, [1, 1], 3)
    except AssertionError as error:
        check(str(error) == "negative remaining marginal", "incorrect mutation rejection")
    else:
        raise AssertionError("accepted excessive joint cell")
    print("rejected four crisp combinations and an inconsistent paired cell")


if __name__ == "__main__":
    fixture()
    profiles()
