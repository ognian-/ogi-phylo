"""Trailing common-witness maps and exact localizations on ten paid d10 walks.

python3 -B tests/topology_family/a15_temporal_windows.py RESULTS_ROOT OUT
"""
import argparse
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

from a13_response_junction import Fitch
from campaign import table
from optimal import check
from strassen_exchange import forward, pair
from strassen_founders import productions
from strassen_windows import complexes, labels, paths, put, supports, survives


def gram(trees, f, n):
    """Accepting sibling signatures and the two exact query automata."""
    root = (1 << n) - 1
    rules = dict(sorted(productions(trees, n).items()))
    chart = forward(f, rules)
    ref = f.leaves[0], 0
    best = min(pair(f, x, ref)[1] for x in chart[root])
    # Each live child knows all adjacent ways to reach an accepting parent.
    incoming = defaultdict(list)
    for c, splits in rules.items():
        for l, r in sorted(splits):
            incoming[l].append((c, r))
            incoming[r].append((c, l))
    live = {root: {x: 0 for x in chart[root] if pair(f, x, ref)[1] == best}}
    for m in sorted(set(chart) - {0, root}, reverse=True):
        classes = {}
        live[m] = {}
        for x in chart[m]:
            signs = []
            for c, sib in incoming[m]:
                for y in live[sib] if sib in live else chart[sib]:
                    result = live[c].get(pair(f, x, y))
                    if result is not None:
                        signs.append((c, sib, y, result))
            if signs:
                live[m][x] = classes.setdefault(tuple(signs), len(classes))
    common = set.intersection(*(set(t) for t in trees)) | {root}
    separated = {m for m in common if len(set(live[m].values())) == 1}
    check(root in separated, "missing best tree")

    def partition(bits):
        return {v: min(m for m in bits if v & m == v) for v in rules}

    def queries(demands):
        # Each query is a separate named conjunction. Never OR child masks.
        full = (1 << (len(demands) + 1)) - 1
        members = defaultdict(int)
        for k, ts in enumerate(demands):
            for v in ts:
                members[v] |= 1 << k
        any_price = {m: full for m in f.leaves}
        accepted = {m: {(f.leaves[m], 0): full} for m in f.leaves if m}
        for c, splits in rules.items():
            dest = accepted[c] = defaultdict(int)
            any_price[c] = 0
            for l, r in splits:
                allowed = full
                for m, bits in members.items():
                    if m != c and m & c == m and m & l and m & r:
                        allowed &= ~bits
                any_price[c] |= any_price[l] & any_price[r] & allowed
                for x, u in accepted[l].items():
                    for y, v in accepted[r].items():
                        z = pair(f, x, y)
                        if z in live[c]:
                            dest[z] |= u & v & allowed
        hits = 0
        for bits in accepted[root].values():
            hits |= bits
        check(hits >> len(demands) == 1 and not (hits & ~any_price[root]), "invalid inclusion")
        return any_price[root], hits

    return [best, len(rules), len(common), len(separated)], queries, partition(common), partition(separated)


def fill(vertices, tags, common, flag, grammar):
    stats, ask, structural, optimum = grammar
    # Ask each historical edge as well as each missing triangle so that a
    # missing lower face at minimum is never credited as a genuine triple.
    edges = {(i, j): 1 << (j * (j - 1) // 2 + i) for i, j in combinations(range(len(tags)), 2)
             if tags[i] & tags[j]}
    missing = []
    for i, j in edges:
        for k in range(j+1, len(tags)):
            if (i, k) in edges and (j, k) in edges and not tags[i] & tags[j] & tags[k]:
                missing.append((i, j, k))
    demands = [*edges, *missing]
    feasible, accepts = ask([tuple(vertices[i] for i in t) for t in demands])
    check(feasible & ((1 << len(edges)) - 1) == (1 << len(edges)) - 1, "lost historical edge")
    live = {ij for k, ij in enumerate(edges) if accepts >> k & 1}
    all_b, best_b = common.copy(), common.copy()
    counts = Counter()
    for k, t in enumerate(missing, len(edges)):
        parts = len({structural[vertices[i]] for i in t})
        owners = len({optimum[vertices[i]] for i in t})
        check(owners <= parts, "invalid refinement")
        faces = list(combinations(t, 2))
        boundary = sum(edges[e] for e in faces)
        if feasible >> k & 1:
            put(all_b, boundary)
        else:
            check(parts == 1, "structural obstruction crosses exchangeable components")
            counts["absent"] += 1
        if accepts >> k & 1:
            check(all(e in live for e in faces), "optimum with dead edge")
            put(best_b, boundary)
            counts["best"] += 1
        elif all(e in live for e in faces):
            check(owners == 1, "irreducible optimum obstruction crosses independent factors")
            counts["intrinsic"] += 1
            counts["priced"] += (feasible >> k) & 1
        counts["local"] += owners == 1
    check(len(common) <= len(best_b) <= len(all_b) <= len(flag), "invalid image rank")
    return [*stats, len(live), counts["local"], counts["absent"], counts["best"],
            counts["intrinsic"], counts["priced"], len(flag)-len(best_b), len(flag)-len(all_b)]


def maps(old, new, union):
    joint = old.copy()
    for b in new.values():
        put(joint, b)
    left, right, both = [survives(f, union) for f in (old, new, joint)]
    common = left + right - both
    check(0 <= common <= min(left, right), "invalid common image")
    return left, right, common


def run(source):
    journeys, _, columns, n = paths(source)
    f = Fitch(columns)
    initial = [j[0][1] for j in journeys]
    old = {}
    for budget in (0, 2, 4, 6, 8, 11):
        trees = [t for journey in journeys
                 for t in [tree for paid, tree in journey if paid <= budget * 10**6][-2:]]
        grammar = gram(trees, f, n)
        for support in (2, 3):
            vertices = labels(initial, lambda k: k == support)
            tags = supports(vertices, trees)
            metrics, common, flag = complexes(tags)
            prev, prev_flag = old.get(support, (trees, flag))
            union = complexes(supports(vertices, [*prev, *trees]))[1]
            left, right, shared = maps(prev_flag, flag, union)
            check(right <= metrics[-1], "invalid image")
            truth = fill(vertices, tags, common, flag, grammar)
            check(truth[9] <= truth[8] <= truth[5] <= metrics[2], "invalid localization")
            yield [support, budget, len(trees), len(set(trees)), len(vertices), *metrics, left, right, shared, *truth]
            old[support] = trees, flag


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    # Equal ranks with disjoint surviving cycles in the common comparison window.
    disconnected = [3, 5, 6, 24, 40, 48]
    _, common, flags = complexes(disconnected)
    first = complexes([3, 5, 6, 0, 0, 0])[2]
    second = complexes([0, 0, 0, 3, 5, 6])[2]
    check(maps(first, second, common) == (1, 1, 0) and maps(flags, first, common) == (2, 1, 1),
          "image intersection control")
    table(args.out / "temporal-windows.tsv",
          "support millions observations unique vertices edges triangles missing common_b1 flag_b1 kernel "
          "prev_image now_image common_image grammar_best parents universal separable best_edges local_missing "
          "absent best_missing intrinsic feasible_intrinsic residual_best residual_any", run(args.source))


if __name__ == "__main__":
    main()
