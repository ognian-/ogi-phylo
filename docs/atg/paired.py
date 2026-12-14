"""Experimental fixed-Source bounds from pair prices through physical choices."""

import json
import sys
from copy import copy
from functools import lru_cache
from itertools import combinations
from math import comb
from time import process_time

import numpy as np
from implicit_lift import (
    C,
    Deck,
    P,
    checked,
    compatible,
    conditional_cover,
    exact,
    marginal,
    pareto,
    select,
    solve,
    subsets,
    triple_cover,
)

PAIRS = tuple(combinations(P, 2))
PAIR_IDX = {ij: k for k, ij in enumerate(PAIRS)}
LEFT, RIGHT = np.array(PAIRS).T
TRIPLES = tuple(combinations(P, 3))


def product_lift(x):
    for axis in (1, 2):
        x = np.minimum(x, x.min(axis=axis, keepdims=True) + 1)
    return x


def pairwise(d, floors):
    # Reuse a 4x4 array for each projected two-site state word.
    leaf = {}
    variable = set()
    below = {}
    for v in reversed(d.order):
        gs = d.groups[v]
        if not gs:
            states = d.leaf_states[v]
            if states not in leaf:
                x = (np.array(states)[:, None] != np.arange(4)).astype(np.int32)
                leaf[states] = x[LEFT, :, None] + x[RIGHT, None, :]
            below[v] = leaf[states]
            continue
        if any(len(g) > 1 or g[0] in variable for g in gs):
            variable.add(v)
        acc = np.zeros((len(PAIRS), 4, 4), dtype=np.int32)
        for g in gs:
            if len(g) == 1:
                acc += below[g[0]]
            else:
                acc += np.minimum.reduce([below[c] for c in g])
        below[v] = product_lift(acc) if v != d.root else acc
    ref = np.array(d.reference)
    flat = np.array(floors)
    base = flat[LEFT] + flat[RIGHT]
    root = np.full((len(PAIRS), 4, 4), 10**7, dtype=np.int32)
    root[np.arange(len(PAIRS)), ref[LEFT], ref[RIGHT]] = 0
    pair = (root + below[d.root]).min(axis=(1, 2)) - base
    up = {d.root: root}
    forced = {}
    for v in d.order:
        if v not in variable:
            continue
        active = []
        acc = up.pop(v).copy()
        for j, g in enumerate(d.groups[v]):
            val = (
                below[g[0]] if len(g) == 1 else np.minimum.reduce([below[c] for c in g])
            )
            acc += val
            if len(g) > 1 or g[0] in variable:
                active.append((j, g, val))
        for j, g, val in active:
            other = acc - val
            out = product_lift(other)
            for c in g:
                if c in variable:
                    up[c] = np.minimum(up[c], out) if c in up else out
                if len(g) > 1:
                    row = (other + below[c]).min(axis=(1, 2)) - base
                    assert np.all(row >= pair)
                    forced[v, j, c] = tuple(row.tolist())
    return tuple(pair.tolist()), forced


def joint_paths(d, single, forced, pair):
    neutral = (0,) * len(P) + pair
    mat = {}
    peak = 0
    for v in reversed(d.order):
        acc = [neutral]
        for j, g in enumerate(d.groups[v]):
            if len(g) == 1:
                opts = mat[g[0]]
            else:
                opts = pareto(
                    tuple(map(max, single[v, j, c] + forced[v, j, c], row))
                    for c in g
                    for row in mat[c]
                )
            if opts == [neutral]:
                continue
            if acc == [neutral]:
                acc = opts
            else:
                acc = pareto(tuple(map(max, u, z)) for u in acc for z in opts)
            peak = max(peak, len(acc))
        mat[v] = acc
    return mat[d.root], peak


def evaluate(paths, pair, triples, selected=None):
    rows = np.array(paths)
    i, j, k = np.array(triples).T
    x, y, z = (rows[:, u] for u in (i, j, k))
    if selected is None:
        selected = np.ones(len(PAIRS), dtype=bool)
    common = np.where(np.asarray(selected), rows[:, len(P) :], np.asarray(pair))
    a, b, c = (
        common[:, [PAIR_IDX[t] for t in zip(u, v)]] for u, v in ((i, j), (i, k), (j, k))
    )
    return np.maximum.reduce(
        [x + y + z, a + z, b + y, c + x, (a + b + c + 1) // 2]
    ).min(axis=0)


def narrow(d, v, j, chosen):
    altered = copy(d)
    altered.groups = list(d.groups)
    reach = {v}
    for node in reversed(d.order):
        gs = list(d.groups[node])
        if node == v:
            if chosen is not None:
                gs[j] = (chosen,)
        else:
            for k, g in enumerate(gs):
                via = tuple(x for x in g if x in reach)
                if via:
                    if chosen is None:
                        gs[k] = tuple(x for x in g if x not in reach)
                        if not gs[k]:
                            reach.add(node)
                    else:
                        gs[k] = via
                        reach.add(node)
        altered.groups[node] = tuple(gs)
    if chosen is None and d.root in reach:
        return
    seen = {d.root}
    for node in d.order:
        if node in seen:
            for g in altered.groups[node]:
                assert len(g)
                seen.update(g)
    altered.order = [x for x in d.order if x in seen]
    return altered


def force_check(d, edge, axes, expected):
    # Independent direction. Force a particular action by deleting bypasses,
    # then query the old compact state-word oracle on that restricted Source.
    altered = narrow(d, *edge)
    assert solve(altered, axes)[0]["value"] == expected


def split_cases(d, sites, floor):
    # Post-hoc diagnostic on two unresolved triples with a fixed physical pivot.
    v, j = 415, 0
    triples = [
        tuple(sites.index(i) for i in t)
        for t in ((1762, 1484, 1390), (1764, 1484, 1390))
    ]
    rows = []
    for c in [*d.groups[v][j], None]:
        restricted = narrow(d, v, j, c)
        if restricted is None:
            continue
        floors, _, single, _ = marginal(restricted)
        pair, forced = pairwise(restricted, floors)
        paths, _ = joint_paths(restricted, single, forced, pair)
        delta = evaluate(paths, pair, triples) + np.array(
            [sum(floors[i] - floor[i] for i in t) for t in triples]
        )
        print("pivot", v, j, c, *delta)
        rows.append(delta)
    assert np.all(np.min(rows, axis=0) == 6)


def cover12(rows):
    # Branch on the largest unfulfilled pair demand. Enumerate splits of its
    # deficit. Extra changes that other constraints need can be paid later.
    @lru_cache(None)
    def residual(edges):
        if not edges:
            return 0
        demand, i, j = max(edges)
        best = 10**8
        for pay in range(demand + 1):
            rest = []
            for n, u, v in edges:
                if i == u or i == v:
                    n -= pay
                if j == u or j == v:
                    n -= demand - pay
                if n > 0:
                    rest.append((n, u, v))
            best = min(best, demand + residual(tuple(rest)))
        return best

    best = 10**8
    for row in rows:
        rem = tuple(
            (n - row[i] - row[j], i, j)
            for n, (i, j) in zip(row[len(P) :], PAIRS)
            if n > row[i] + row[j]
        )
        best = min(best, sum(row[: len(P)]) + residual(rem))
    return best


T_IDX = np.array([[PAIR_IDX[q] for q in combinations(t, 2)] for t in TRIPLES])
BUDGETS = (3, 6, 12, 24)


def predictions(pair, baseline, old):
    """These orderings use unconditional pair prices and singleton paths only."""
    gap = np.asarray(pair)
    # A row treats an ordered site pair as a candidate and the third site
    # as a recipient. A unit here can overlap other constraints.
    coupled = np.zeros((len(PAIRS), len(P)))
    for t, edges, j in zip(TRIPLES, T_IDX, baseline):
        for k, edge in zip(reversed(t), edges):
            coupled[edge, k] = max(0, gap[edges].sum() - j)
    # Pair penalties might recur on top of singleton excesses. This scenario
    # is only a prediction of which exact conditional calculation to buy.
    x = np.array(old)
    scores = x[:, LEFT] + x[:, RIGHT]
    hypothetical = np.hstack((x, scores + gap))
    forecast = []
    for edge in range(len(PAIRS)):
        active = np.arange(len(PAIRS)) == edge
        forecast.append(
            (evaluate(hypothetical, pair, TRIPLES, active) - baseline).sum()
        )
    u, s, _ = np.linalg.svd(coupled, full_matrices=False)
    keep = (s >= s[1] - 1e-8) & (s > 1e-8)
    modes = u[:, keep] * s[keep]
    return {
        "uniform": np.zeros_like(gap),
        "pair-gap": gap,
        "pair-pressure": coupled.sum(axis=1),
        "pair-l2": (coupled**2).sum(axis=1),
        "rank-two": (modes**2).sum(axis=1),
        "leverage": (u[:, keep] ** 2).sum(axis=1),
        "forecast": np.array(forecast),
    }


def captures(paths, pair, baseline, priorities):
    # Every triple depends on just three rows. Integrate exactly over all
    # tie breaks by sampling the cutoff tie class without replacement.
    rows = np.array(paths)
    i, j, k = np.array(TRIPLES).T
    x, y, z = (rows[:, u] for u in (i, j, k))
    reward = np.zeros((len(TRIPLES), 8), dtype=int)
    flags = np.arange(8)[:, None] >> np.arange(3) & 1
    for mask, flag in enumerate(flags):
        a, b, c = np.where(
            flag, rows[:, len(P) :][:, T_IDX], np.array(pair)[T_IDX]
        ).transpose(2, 0, 1)
        reward[:, mask] = (
            np.maximum.reduce(
                [x + y + z, a + z, b + y, c + x, (a + b + c + 1) // 2]
            ).min(axis=0)
            - baseline
        )
    assert np.all(reward[:, 0] == 0) and np.all(reward >= 0)
    active = np.nonzero(reward[:, 7])[0]
    scores = {}
    for method, raw in priorities.items():
        rank = np.round(raw, 8)
        out = []
        for quota in BUDGETS:
            cutoff = sorted(rank, reverse=True)[quota - 1]
            n = int((rank == cutoff).sum())
            take = quota - int((rank > cutoff).sum())
            mean = 0
            for t in active:
                vals = rank[T_IDX[t]]
                tied = vals == cutoff
                for m, f in enumerate(flags):
                    if any((f != (vals > cutoff)) & ~tied):
                        continue
                    a = take - int(f[tied].sum())
                    b = n - int(tied.sum())
                    if 0 <= a <= b:
                        mean += int(reward[t, m]) * comb(b, a) / comb(n, take)
            out.append(mean)
        scores[method] = np.array(out)
    return scores


def panel(name, kind, info):
    sites = select(info, kind)
    if sites is None:
        return
    print(name, kind, flush=True)
    d = Deck(checked(info["source"]), sites)
    d.validate(Deck(checked(info["observations"]), sites))
    t = process_time()
    floor, _, single, _ = marginal(d)
    old = compatible(d, single)
    t1 = process_time()
    pair, forced = pairwise(d, floor)
    t2 = process_time()
    assert set(single) == set(forced)
    assert all(
        f[pi] >= single[k][i] + single[k][j]
        for k, f in forced.items()
        for pi, (i, j) in enumerate(PAIRS)
    )
    paths, peak = joint_paths(d, single, forced, pair)
    t3 = process_time()
    truth, _, _ = exact(d)
    t4 = process_time()
    values = subsets(tuple(a - b for a, b in zip(row, floor)) for row in truth)
    assert pair == tuple(values[(1 << i) + (1 << j)] for i, j in PAIRS)
    target = np.array([values[sum(1 << i for i in triple)] for triple in TRIPLES])
    c = []
    baseline = []
    for triple in TRIPLES:
        p = [pair[PAIR_IDX[x]] for x in combinations(triple, 2)]
        c.append(triple_cover(*p))
        baseline.append(conditional_cover(old, triple, *p))
    baseline = np.array(baseline)
    got = evaluate(paths, pair, TRIPLES)
    assert np.array_equal(
        evaluate(paths, pair, TRIPLES, np.zeros(len(PAIRS), bool)), baseline
    )
    assert (baseline <= got).all() and (got <= target).all()
    check = max(
        (
            (price - max(pair[pi], single[key][i] + single[key][j]), key, pi)
            for key, vals in forced.items()
            for pi, price in enumerate(vals)
            for i, j in [PAIRS[pi]]
        )
    )
    _, key, pi = check
    axes = PAIRS[pi]
    force_check(d, key, axes, forced[key][pi] + sum(floor[i] for i in axes))
    j12 = cover12([row + pair for row in old])
    new12 = cover12(paths)
    assert j12 <= new12 <= values[-1]
    priorities = predictions(pair, baseline, old)
    ranking = captures(paths, pair, baseline, priorities)
    print(
        "full12",
        j12,
        new12,
        values[-1],
        "unresolved",
        [
            (tuple(sites[i] for i in TRIPLES[t]), int(got[t]), int(target[t]))
            for t in np.nonzero(got < target)[0]
        ],
    )
    print(
        "triple",
        sum(target - c),
        sum(target - baseline),
        sum(target - got),
        "width",
        len(old),
        len(paths),
        peak,
        "cpu",
        *(round(z, 3) for z in (t1 - t, t2 - t1, t3 - t2, t4 - t3)),
        flush=True,
    )

    if name == "d4-early" and kind == "label":
        split_cases(d, sites, floor)
    return ranking


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError(
            "Run this trusted-input research probe with assertions enabled"
        )
    total = {}

    for name, info in json.loads((C / "SOURCE-LOCK.json").read_text())[
        "frames"
    ].items():
        for kind in ("historical", "witness", "label"):
            if not sys.argv[1:] or name in sys.argv[1:]:
                result = panel(name, kind, info)
                if result:
                    for m, row in result.items():
                        total[m] = total.get(m, 0) + row
    for method, vals in total.items():
        print(method, *np.round(vals, 3))
