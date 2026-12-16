"""Mechanistic benchmark for the biallelic, initially multifurcating family.

A word fixes the ten children at the one open node. Compress binary subtrees
to Fitch messages and forecast four greedy compatible refinement steps. This
uses no suffix, native solver or proof. It need not predict another producer.
"""

import itertools

import numpy as np

from directed_geometry import check
from frontier_trials import tree


def binary(x):
    labels = list(x["leaves"])
    data = np.stack(
        [
            np.frombuffer(s.encode(), np.uint8)
            for s in [x["reference"], *[x["leaves"][k] for k in labels]]
        ]
    )
    mutant = data != data[0]
    check(
        np.all(
            np.where(mutant, data, 0).max(0)
            == np.where(mutant, data, 0).sum(0) // np.maximum(1, mutant.sum(0))
        ),
        "expected biallelic columns",
    )
    return dict(zip(labels, (1 + mutant[1:]).astype(np.int32), strict=True))


def messages(topology, leaves):
    def descend(node):
        if isinstance(node, str):
            return leaves[node], 0
        (a, m), (b, n) = map(descend, node)
        return np.where(a & b, a & b, a | b), m + n + ((a & b) == 0)

    return list(map(descend, topology))


def refine(children, blocks):
    """Nodes are bit masks of the ten initial branches. Refine exposed stars."""
    m = len(children)
    root = (1 << m) - 1
    nodes = sorted(blocks | {root} | {1 << i for i in range(m)})
    kids = {n: [] for n in nodes}
    for n in nodes[:-1]:
        parent = next(k for k in nodes if k != n and (k & n) == n)
        kids[parent].append(n)
    # state masks 1=reference, 2=other, 3=both
    free = {}
    actual = {}
    floor = sum(c[1] for c in children)
    exact = floor
    for n in nodes:
        if not kids[n]:
            actual[n] = free[n] = children[n.bit_length() - 1][0]
            continue

        def votes(bank, n=n):
            a = np.stack([bank[k] for k in kids[n]])
            return (a == 1).sum(0), (a == 2).sum(0)

        ref, alt = votes(actual)
        actual[n] = (ref >= alt).astype(int) + 2 * (ref <= alt)
        exact = exact + np.minimum(ref, alt)
        ref, alt = votes(free)
        free[n] = np.where((ref == 0) ^ (alt == 0), 1 + (ref == 0), 3)
        floor = floor + ((ref > 0) & (alt > 0))
    floor = floor + (free[root] == 2)
    exact = exact + (actual[root] == 2)
    diff = exact - floor
    check((diff >= 0).all(), "negative refinement slack")
    additions = set()
    for site in np.argsort(-diff, kind="stable"):
        if not diff[site]:
            break
        request = [(root, 1)]
        groups = []
        while request:
            n, state = request.pop()
            if not kids[n]:
                continue
            here = free[n][site]
            if len(kids[n]) == 2:
                chosen = (
                    state if any(free[k][site] & state for k in kids[n]) else 3 - state
                )
                request.extend((k, chosen) for k in kids[n])
                continue
            # At a biallelic star a sole compulsory base wins. With both
            # required, ambiguous children retain the inherited base.
            part = 0
            for k in kids[n]:
                options = free[k][site] & here
                chosen = state if options & state else options
                if chosen == 1:
                    part |= k
                request.append((k, chosen))
            groups.extend(
                v for v in (part, n ^ part) if v and v != n and v not in kids[n]
            )
        if all((g & h) in (0, g, h) for g in groups for h in additions):
            additions.update(groups)
    return int(exact.sum()), additions


def predict(x, codes, prices, steps=4):
    leaves = binary(x)
    out = {}
    for code in np.unique(codes):
        children = messages(tree(x, *divmod(int(code), 256)), leaves)
        blocks = set()
        scores = []
        for _ in range(steps + 1):
            s, new = refine(children, blocks)
            scores.append(s)
            if not new:
                break
            blocks.update(new)
        check(
            scores[0] == prices[code]
            and all(a >= b for a, b in itertools.pairwise(scores)),
            "word cost",
        )
        out[int(code)] = scores + [scores[-1]] * (steps + 1 - len(scores))
    return np.array([[out[v] for v in row] for row in codes])
