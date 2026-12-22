#!/usr/bin/env python3
"""Literal trees and full score grids verify partial joint cells and LP certificates."""
from collections import Counter
from itertools import product
from random import Random

from a19_d2_small import all_trees, literal
from a20_d2 import geometry
from a21_joint import margins, pair, trees
from a22_joint_prices import check, model, price, simplex, verify


def reject(fn, msg):
    try:
        fn()
    except AssertionError as error:
        check(str(error) == msg, "wrong reason for rejection")
        return
    raise AssertionError("accepted invalid receipt")


def grid():
    # A true score of five shares the single-score tail bin with larger
    # scores. It becomes distinguishable where an exact joint cell is known.
    rng = Random(29941)
    full = {x: 1+rng.randrange(100) for x in product(range(1, 7), repeat=4)}
    rows = [[0]*5 for _ in range(4)]
    for scores, amount in full.items():
        for r, s in zip(rows, scores):
            r[min(5, s)-1] += amount
    for sizes in ([1, 1, 2, 1], [1, 4, 1, 1]):
        k = 0
        for slack in range(7):
            feasible = sum(v for scores, v in full.items() if
                           sum(m*max(0, i-2) for m, i in zip(sizes, scores)) <= slack)
            previous = sum(full.values())
            known = {}
            for shape in (None, (4, 3), (2, 4), (5, 2), (2, 5), (3, 4)):
                if shape:
                    cells = known.setdefault((0, 1), {})
                    for i, j in product(range(1, shape[0]+1), range(1, shape[1]+1)):
                        cells[i, j] = sum(v for x, v in full.items() if x[:2] == (i, j))
                bound, (den, dual, primal), _ = price(rows, known, sizes, slack)
                check(feasible <= bound <= previous, "inconsistent grid upper")
                if slack in (0, 3) and shape in (None, (3, 4)):
                    direct = price(rows, known, sizes, slack, compress=False)
                    check(direct[0] == bound and sum(direct[1][2].values())*den ==
                          sum(primal.values())*direct[1][0], "coarsening changed LP value")
                previous = bound
                k += 1
            known[2, 3] = {(i, j): sum(v for x, v in full.items() if x[2:] == (i, j))
                           for i, j in product(range(1, 4), range(1, 3))}
            together = price(rows, known, sizes, slack)[0]
            check(feasible <= together <= previous, "inconsistent disjoint pairs")
            k += 1
        print("verified", k, "grid bounds on", len(full), "profiles with multiplicities", *sizes)
    args = (*model(rows, known), sizes, slack, den)
    reject(lambda: verify(*args, {}, primal), "uncovered tuple")
    reject(lambda: verify(*args, dual, {}), "nonzero primal-dual gap")
    reject(lambda: model(rows, {(0, 1): {(1, 1): sum(rows[0])}}), "overspent marginal")
    det, y, x, _ = simplex([1]*3, [(0, 1), (0, 2), (1, 2)])
    check(det == 2 and y == [1, 1, 1] and sum(x.values()) == 3, "lost fractional optimum")
    print("verified half-integral packing and three rejection controls")


def named():
    # Seven interior terminals and one exterior. The fourth mark has
    # two disjoint explanations before the required outgroup change.
    n = 7
    full = (1 << n)-1
    ext = 2*full+1
    marks = [(7, ext ^ 71, [7, 71]), (56, ext ^ 56, [56]), (3, ext ^ 3, [3]), (31, 96, [31, 96])]
    groups = [[1], [2], [3, 4], [5]]
    sizes = list(map(len, groups))
    probes = [(s, 0, mark[2]) for group, mark in zip(groups, marks) for s in group]
    weights = Counter(x for s, m, cuts in probes for x in cuts)
    row = dict(parts=[(full, [1 << j for j in range(n)])], factor=1,
               target=1, events=[(full, list(weights.items()))], probes=probes)
    stages = [dict(remove=g, mark=[full, l, r]) for g, (l, r, _) in zip(groups, marks)]
    check(geometry(row, stages) == 7, "unexpected incidence")
    mass = Counter()
    feasible = Counter()
    for tree in all_trees(full, set()):
        cuts = set()
        scores = []
        for l, r, _ in marks:
            cost, state, _ = literal(tree, l, r, cuts)
            outside = 1 if l >> n else 2 if r >> n else 3
            scores.append(cost+(not state & outside))
        c = sum(bool(set(options) & cuts) for _, _, options in probes)
        mass[c, *scores[:2]] += 1
        feasible[c] += sum(m*max(0, s-2) for m, s in zip(sizes, scores)) <= c-row['target']
    check(sum(mass.values()) == trees(n), "wrong named volume")
    charts = {}
    for h, k in ((4, 3), (2, 4), (5, 2), (2, 5), (3, 4)):
        observed, _ = pair(row, stages, len(probes), h, k, prune=True)
        check(observed == Counter({x: v for x, v in mass.items() if x[1] <= h and x[2] <= k}),
              "incorrect named histogram")
        for c, i, j in product(range(len(probes)+1), range(1, h+1), range(1, k+1)):
            charts.setdefault(c, {})[i, j] = observed[c, i, j]
    tables = [t for t, _ in margins(row, stages, 4)]
    solo = joint = 0
    for c in range(1, len(probes)+1):
        rows = [[t[c, i] for i in range(1, 6)] for t in tables]
        solo += price(rows, {}, sizes, c-1)[0]
        bound = price(rows, {(0, 1): charts[c]}, sizes, c-1)[0]
        check(bound == feasible[c], "literal LP disagreement")
        joint += bound
    check(0 < joint < solo, "no joint gain")
    print("verified", trees(n), "literal trees,", solo, "scalar,", joint, "joint and exact")


if __name__ == '__main__':
    named()
    grid()
