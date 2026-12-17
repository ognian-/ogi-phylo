"""Price a common two-level cut across all minimum Hamming completions."""

import argparse
import json
import warnings
from pathlib import Path

import numpy as np
from construct_records import require
from scipy.optimize import linprog
from stitches_growth_cuts import completions, debit, parts, words


def spanning(graph, weights):
    vertices, edges = graph
    parent = {j: j for j in vertices}

    def find(a):
        while parent[a] != a:
            a = parent[a]
        return a

    charges = np.zeros(len(weights), int)
    for a, b, c in sorted(edges, key=lambda r: weights[r[2]]):
        x, z = find(a), find(b)
        if x != z:
            parent[x] = z
            charges[c] += 1
    require(charges.sum() == len(vertices) - 1, "disconnected graph")
    return charges


def split(graphs, limits, steps=120):
    cuts = []
    for step in range(steps):
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected:")
            out = linprog(
                [0] * len(limits) + [-1],
                cuts or None,
                [0] * len(cuts) or None,
                bounds=[(0, 1)] * len(limits) + [(0, 100)],
                options={"threads": 1},
            )
        require(out.success, "separation failure")
        y, t = out.x[:-1], out.x[-1]
        if t < 1.0e-7:
            return None
        changed = False
        for g in graphs:
            gap = spanning(g, y) - limits
            if gap @ y < t - 1e-8:
                cuts.append([*(-gap), 1])
                changed = True
        if not changed:
            return np.rint(2 * y).astype(int)
    return None


def exact(graphs, weights, base):
    masks = [sum(1 << j for j, v in enumerate(weights) if v >= k) for k in (1, 2)]

    def value(g):
        v, e = g
        amount = sum(len(parts(v, e, m)) - 1 for m in masks)
        require(
            amount == spanning(g, weights) @ weights, "rank and spanning price differ"
        )
        return amount

    return int(min(map(value, graphs)) - base @ weights)


def run(a):
    raw = np.load(a.raw)["raw"]
    floors = raw.max(axis=1).astype(int)
    d = np.load(a.results)
    cost = d["cost"]
    failure = d["failure"]
    ids = np.flatnonzero(failure.any(axis=1))
    cuts = {}
    missing = 0
    M = d["M"][ids]
    rhs = d["rhs"][ids]
    for i, packed in enumerate(M):
        s = packed[1 : packed[0] + 1].tolist()
        obs = words(raw, s)
        h = int(rhs[i]) - len(obs) + 1
        g = completions(obs, len(s), h)
        f = failure[ids[i]]
        for m in set(map(int, f)) - {0}:
            cols = [v for j, v in enumerate(s) if (m >> j) & 1]
            W = debit(g, m, s, floors)
            ix = np.flatnonzero(f == m)
            rejected = ix[cost[ix][:, cols].sum(axis=1) >= W + floors[cols].sum()]
            for limits in np.unique(cost[rejected][:, s], axis=0):
                weights = split(g, limits)
                if weights is None:
                    missing += 1
                    continue
                W = exact(g, weights, floors[s])
                if W > (limits - floors[s]) @ weights and 0 < W <= 2 * len(obs):
                    cols = np.repeat(s, weights).tolist()
                    bound = int(rhs[i] - floors[s].sum())
                    gap = cost[:, s].sum(axis=1) - int(rhs[i])
                    hit = W * gap + cost[:, cols].sum(axis=1) - floors[cols].sum() < W
                    cuts[tuple(s), tuple(cols)] = ([s, bound, cols, W], hit)
                else:
                    missing += 1
    result = [r for r, z in cuts.values()]
    hits = (
        np.vstack([z for r, z in cuts.values()]).any(axis=0)
        if cuts
        else np.zeros(len(cost), bool)
    )
    print(
        "lift",
        len(cuts),
        "missed",
        missing,
        "coverage",
        int(hits.sum()),
        np.flatnonzero(hits).tolist(),
        flush=True,
    )
    a.out.with_suffix(".cuts").write_text(json.dumps(result))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["raw", "results", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
