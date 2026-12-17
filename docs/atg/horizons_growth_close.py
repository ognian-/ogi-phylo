"""Pack invariant mutation sets with independently chosen path representatives."""

import ctypes
import json
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from reversals_growth_packing import clique
from reversals_growth_union import dominators

N = 298
T = N * (N - 1) // 2
PAIRS = [(b, a) for a in range(N) for b in range(a)]


def outside(lib, p, raw):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).avoid_graphs
    fn.argtypes = [P, P, P]
    fn.restype = I
    p = np.ascontiguousarray(p, np.int32)
    raw = np.ascontiguousarray(raw, np.uint8)
    require(p.shape == raw.shape == (667, N), "terminal table")
    out = np.empty((T, N), np.int32)
    require(fn(p.ctypes.data, raw.ctypes.data, out.ctypes.data), "path avoidance")
    return out


def links(lib, avoid, labels, pairs):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).links
    fn.argtypes = [P, P, I, P, I, P]
    fn.restype = I
    labels = np.ascontiguousarray(labels, np.int32)
    pairs = np.ascontiguousarray(pairs, np.int32)
    require(
        labels.shape == (N,)
        and pairs.shape == (len(pairs), 2)
        and 1 <= len(pairs) <= 6000
        and avoid.shape == (T, N)
        and avoid.dtype == np.int32
        and avoid.flags.c_contiguous,
        "path classes",
    )
    out = np.zeros((len(pairs), len(pairs)), np.int32)
    require(
        fn(
            avoid.ctypes.data,
            labels.ctypes.data,
            int(labels.max()) + 1,
            pairs.ctypes.data,
            len(pairs),
            out.ctypes.data,
        ),
        "conflict graph",
    )
    return out


def clause(s, ids, keys, words, info, merge):
    paths = [[int(words[u]), int(words[v])] for u, v in keys[ids]]
    links = []
    for i, j in combinations(ids, 2):
        n = int(info[i, j] or info[j, i]) - 1
        require(n >= 0, "unproved pair")
        a, b = divmod(n, T)
        links.append([*PAIRS[a], *PAIRS[b]])
    return {"site": int(s), "paths": paths, "links": links, "merge": bool(merge)}


def solve(lib, avoid, s, p, raw, budget, limits):
    representatives, labels = np.unique(p[s], return_inverse=True)
    letters = raw[s, representatives]
    k = len(letters)
    if k <= 1:
        return [], None
    if k > limits:
        return [], None
    pairs = np.array(list(combinations(range(k), 2)))
    contrasting = letters[pairs[:, 0]] != letters[pairs[:, 1]]
    live = np.flatnonzero(contrasting)
    if len(live) < budget - 1:
        return [], None
    info = links(lib, avoid, labels, pairs)
    graph = (info | info.T) != 0

    def find(ids, need):
        if len(ids) < need:
            return None
        subset = graph[ids][:, ids]
        keep = dominators(subset)
        if len(keep) < need:
            return None
        got, _fuel = clique(subset[keep][:, keep], need, 4000)
        if got:
            return ids[keep[got]].tolist()

    witness = find(live, budget + 1)
    if witness:
        return [], clause(s, witness, pairs, representatives, info, False)
    pending = []
    for j in np.flatnonzero(~contrasting):
        u, v = representatives[pairs[j]]
        if p[s, u] == p[s, v]:
            continue
        support = find(live[graph[j, live]], budget - 1)
        if support:
            pending.append(
                clause(s, [*support, int(j)], pairs, representatives, info, True)
            )
            p[s, p[s] == p[s, v]] = p[s, u]
    return pending, None


def expose(lib, raw, prices, p, steps, limit):
    p = p.copy()
    rows = []
    active = [
        int(s)
        for s in np.flatnonzero(prices > 0)
        if len(np.unique(p[s])) > prices[s] + 1
    ]
    order = list(dict.fromkeys([542, 611, 38, 56, *active]))
    for turn in range(steps):
        old = len(rows)
        avoid = outside(lib, p, raw)
        for s in order:
            new, hit = solve(lib, avoid, s, p, raw, int(prices[s]), limit)
            rows.extend(new)
            if hit:
                return [*rows, hit], True, p
        if len(rows) == old:
            break
    return rows, False, p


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
        rows, hit, p = expose(a.lib, raw, c[i], history[i], a.steps, a.limit)
        a.out.with_suffix(f".{k}.json").write_text(json.dumps(rows))
        print(
            k,
            hit,
            len(rows),
            rows[-1]["site"] if hit else None,
            [(j, len(set(p[j]))) for j in (542, 611)],
            round(monotonic() - t, 1),
            flush=True,
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ["data", "lib", "out"]:
        cli.add_argument(k, type=Path)
    cli.add_argument("--steps", type=int, default=5)
    cli.add_argument("--limit", type=int, default=72)
    cli.add_argument("--ids", type=int, nargs="+")
    run(cli.parse_args())
