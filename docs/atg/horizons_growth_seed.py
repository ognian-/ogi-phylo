"""Bootstrap path equality from near-capacity packings of contrasting sites."""

import json
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from horizons_growth_close import PAIRS, outside, solve
from reversals_growth_multisite import short
from reversals_growth_packing import clique
from reversals_growth_union import dominators


def index(paths):
    a = paths.min(axis=1)
    b = paths.max(axis=1)
    return b * (b - 1) // 2 + a


def directed(avoid, A, B):
    return avoid[index(A)[:, None], B[:, 0]] == avoid[index(A)[:, None], B[:, 1]]


def package(s, paths, avoid, merge):
    flags = directed(avoid, paths, paths)
    links = []
    for i, j in combinations(range(len(paths)), 2):
        if not flags[i, j]:
            i, j = j, i
        require(flags[i, j], "unproved pair")
        links.append([*map(int, paths[i]), *map(int, paths[j])])
    return {"site": int(s), "paths": paths.tolist(), "links": links, "merge": merge}


def seed(avoid, s, p, raw, budget, number):
    dist = np.array([np.sum(raw != raw[:, i, None], axis=0) for i in range(298)])
    menu = short(raw, dist, s, number).astype(np.int32)
    matrix = directed(avoid, menu, menu)
    matrix = matrix | matrix.T
    keep = dominators(matrix)
    menu = menu[keep]
    matrix = matrix[keep][:, keep]
    ids, _ = clique(matrix, budget + 1, 5000)
    if ids:
        return [], package(s, menu[ids], avoid, False)
    rows = []
    pairs = np.asarray(PAIRS, np.int32)
    query = pairs[
        (raw[s, pairs[:, 0]] == raw[s, pairs[:, 1]])
        & (p[s, pairs[:, 0]] != p[s, pairs[:, 1]])
    ]
    for part in range(0, len(query), 512):
        q = query[part : part + 512]
        match = directed(avoid, menu, q).T | directed(avoid, q, menu)
        for i, (u, v) in enumerate(q):
            if p[s, u] == p[s, v]:
                continue
            local = np.flatnonzero(match[i])
            if len(local) < budget - 1:
                continue
            hit, _ = clique(matrix[local][:, local], budget - 1, 3000)
            if hit:
                path = np.vstack([menu[local[hit]], [u, v]])
                rows.append(package(s, path, avoid, True))
                p[s, p[s] == p[s, v]] = p[s, u]
    return rows, None


def run(a):
    t = monotonic()
    d = np.load(a.data)
    raw = d["raw"]
    history = d["p"]
    c = d["cost"]
    ids = d["ids"]
    for i, k in enumerate(ids):
        if a.ids and int(k) not in a.ids:
            continue
        p = history[i].copy()
        rows = []
        order = list(dict.fromkeys([542, 611, 38, 56, *map(int, np.flatnonzero(c[i]))]))
        for z in range(a.steps):
            old = len(rows)
            hit = None
            avoid = outside(a.lib, p, raw)
            for s in order:
                sz = len(set(p[s]))
                if sz <= c[i, s] + 1:
                    continue
                if sz > a.limit:
                    new, hit = seed(avoid, s, p, raw, int(c[i, s]), a.neighbors)
                else:
                    new, hit = solve(a.lib, avoid, s, p, raw, int(c[i, s]), a.limit)
                rows.extend(new)
                if hit:
                    rows.append(hit)
                    break
            print(
                k,
                z,
                len(rows) - old,
                len(rows),
                len(set(p[542])),
                hit["site"] if hit else None,
                round(monotonic() - t, 1),
                flush=True,
            )
            a.out.with_suffix(f".{k}.json").write_text(json.dumps(rows))
            np.save(a.out.with_suffix(f".{k}.npy"), p)
            if hit or old == len(rows):
                break


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ["data", "lib", "out"]:
        cli.add_argument(k, type=Path)
    cli.add_argument("--steps", type=int, default=10)
    cli.add_argument("--neighbors", type=int, default=6)
    cli.add_argument("--limit", type=int, default=72)
    cli.add_argument("--ids", type=int, nargs="+")
    run(cli.parse_args())
