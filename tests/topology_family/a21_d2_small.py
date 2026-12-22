#!/usr/bin/env python3
"""Check all reorientations, nested grants and collisions between grants and bans."""
from collections import Counter
from itertools import combinations, product

from a19_d2_small import all_trees, literal
from a20_d2 import check
from a20_d2_once import forbids, setup, solve
from a20_d2_small import main as inherited
from a21_d2_prices import check_cover, quote


def example(groups, n):
    full = (1 << n)-1
    weights = Counter(x for group in groups for x in group)
    return dict(parts=[(full, [1 << i for i in range(n)])], events=[(full, list(weights.items()))],
                probes=[(j, 0, group) for j, group in enumerate(groups)])


def prices():
    # At most one score of three can fit the budget. At least four
    # marks must have score two. There are 60 units of low capacity.
    rows = [[0, 12, 48, 0, 0] for _ in range(5)]
    sizes = [1]*5
    cost, label = quote(rows, {}, 1, sizes, 0)
    check(cost == 15 and label.startswith("d=4 "), "missing fractional price")
    for height in (3, 4):
        bound, _ = quote(rows, {(2, 2): 12, (3, 3): 48}, 1, sizes, height)
        check(bound == 12, "lost known cells")
    try:
        check_cover(1, sizes, 4, [1, 1, 1, 1, 0], 0, (), ())
    except AssertionError as error:
        check(str(error) == "insufficient fractional price", "unexpected rejection")
    else:
        raise AssertionError("accepted insufficient prices")
    # Charge the returned tariffs directly on named score tuples,
    # including score five as the smallest possible tail score.
    profiles = list(product(range(1, 6), repeat=5))
    sizes = [1, 1, 1, 2, 1]
    weights = {x: 1 + sum(i*i for i in x) % 7 for x in profiles}
    rows = [[sum(weights[x] for x in profiles if x[j] == i) for i in range(1, 6)]
            for j in range(5)]
    for height, width4 in ((0, 0), (3, 0), (4, 0), (4, 2)):
        cells = Counter()
        for x in profiles:
            if (x[0] <= height and x[1] <= 3) or (x[0] <= width4 and x[1] == 4):
                cells[x[:2]] += weights[x]
        for slack in (0, 3, 6):
            bound, desc = quote(rows, cells, slack, sizes, height, width4)
            parts = dict(v.split("=") for v in desc.split())
            d = int(parts["d"])
            h, a, b = [list(map(int, parts[k].split(","))) if parts[k] != "-" else []
                       for k in ("h", "rows", "cols")]
            paid = qualifying = 0
            for x in profiles:
                costs = [m*max(0, s-2) for m, s in zip(sizes, x)]
                eligible = sum(costs) <= slack
                price = 0
                if height:
                    loss = costs[0] + costs[1]
                    costs = costs[2:]
                    if x[:2] in cells:
                        costs.insert(0, loss)
                    else:
                        price = a[x[0]-1]+b[x[1]-1]
                for loss, target in zip(reversed(costs), reversed(h)):
                    price += sum(loss+q <= target for q in range(1, d+1))
                check(not eligible or price >= d, "uncovered literal tuple")
                paid += price*weights[x]
                qualifying += eligible*weights[x]
            check(qualifying <= bound == paid//d, "wrong capacity charge")
    print("verified 12 price covers on 3125 tuples, recovered quarter prices and rejected underpayment")


def main():
    n = 7
    full = (1 << n)-1
    universe = 2*full+1
    # 3 and 7 each grant two different sites. All three of the first
    # site's grants can be displayed. Two other sites have disjoint
    # alternatives when viewed from the original exterior branch.
    groups = [(3, 7, 15), (3, 7), (48, 79), (31, 96), (12,), (63,)]
    n, chosen, claims = setup(example(groups, n))[full]
    viable = []
    for pivot in range(n+1):
        def orient(x):
            return universe ^ x if x >> pivot & 1 else x
        if all(orient(x) & orient(y) for group in groups for x, y in combinations(group, 2)):
            viable.append(pivot)
    check(viable == [0, 1, 4, 5, 6] and chosen in viable, "bad choice of outgroup")
    # Each pair can be oriented in isolation. Their permitted branch
    # sets have empty intersection, requiring a conservative fallback.
    try:
        setup(example([(3, 12), (12, 48), (3, 48)], n))
    except AssertionError as error:
        check(str(error) == "no common outgroup", "unexpected rejection")
    else:
        raise AssertionError("accepted an impossible outgroup")
    left, right = 21, 162
    ban = forbids(n, 7, universe ^ 15)
    check(ban == {7, 15}, "wrong completion of free branch")
    observed = {}
    for cap in (1, 3, 6):
        for exclude in (False, True):
            observed[cap, exclude] = Counter()
    trees = triples = excluded = 0
    for tree in all_trees(full, set()):
        trees += 1
        cuts = set()
        score, state, _ = literal(tree, left, right, cuts)
        score += not state & 2
        triples += {3, 7, 15} <= cuts
        excluded += bool(cuts.intersection(ban))
        union = sum(bool(cuts.intersection(group)) for group in groups)
        if score <= 3:
            for (cap, exclude), dist in observed.items():
                if not exclude or not ban.intersection(cuts):
                    dist[min(union, cap), score] += 1
    check(triples and excluded, "unobserved control")
    for pivot in viable:
        for (cap, exclude), dist in observed.items():
            answer = solve((n, pivot, claims), (left, right), cap, ban if exclude else set())
            check(answer == dist, "wrong oriented credit histogram")
    print("verified", trees, "trees,", triples, "triple grants,", excluded, "excluded,",
          len(viable)*len(observed), "histograms and rejected no-common-outgroup case")


if __name__ == "__main__":
    inherited()
    main()
    prices()
