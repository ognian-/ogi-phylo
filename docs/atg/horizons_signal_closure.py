"""Reconcile mutation menus with site prices on every unresolved fan."""

import ctypes
import json
from argparse import ArgumentParser
from functools import lru_cache
from pathlib import Path
from time import process_time

import numpy as np
from horizons_signal_backbone import NonLaminar, hierarchy
from horizons_signal_covers import compatible


def kernel(so):
    f = ctypes.CDLL(str(so.resolve())).soft
    f.argtypes = [
        ctypes.c_int,
        ctypes.c_int,
        ctypes.c_void_p,
        ctypes.c_int,
        ctypes.c_void_p,
        ctypes.c_void_p,
        ctypes.c_void_p,
    ]
    f.restype = ctypes.c_int
    return f


def price(f, tree, dna, pins=None):
    raw = np.ascontiguousarray(dna, dtype=np.int32)
    cols, n = raw.shape
    index = {1 << i: i for i in range(1, n)}
    children = []
    for i, (v, ch) in enumerate(tree.items(), n):
        index[v] = i
        children.append(len(ch))
        children.extend(index[t] for t in ch)
    children = np.array(children, dtype=np.int32)
    output = np.zeros(cols, dtype=np.int32)
    pin = None
    if pins is not None:
        pin = np.array([pins(m) for m in tree], dtype=np.int32)
        assert pin.shape == (len(tree), cols)
    if f(
        n,
        cols,
        raw.ctypes.data,
        n + len(tree),
        children.ctypes.data,
        pin.ctypes.data if pin is not None else None,
        output.ctypes.data,
    ):
        raise RuntimeError("soft")
    return output


def run(root, idx, expansions=300, pinning=True, explain=False):
    tic = process_time()
    M = {
        int(k): v
        for k, v in json.loads((root / f"{idx}.menus.json").read_text()).items()
    }
    if any(not opts for opts in M.values()):
        return
    values = np.loadtxt(root / f"{idx}.in", dtype=int)
    raw = values[:, -298:]
    caps = values[:, 0]
    missing = [i for i in range(len(values)) if caps[i] and i + 1 not in M]
    unchecked = raw[missing]
    groups = []
    for i in missing:
        row = values[i, 1:299]
        g = {}
        for t, p in enumerate(row):
            g[p] = g.get(p, 0) | (1 << t)
        groups.append([(b, int(raw[i, p])) for p, b in g.items() if b.bit_count() > 1])

    @lru_cache(None)
    def pins(m):
        return [next((a for b, a in g if b & m and b & ~m), -1) for g in groups]

    f = kernel(root / "soft.so")

    @lru_cache(None)
    def assess(fixed):
        if not missing:
            return ()
        tree = hierarchy(fixed, raw.shape[1])
        paid = price(f, tree, unchecked, pins if pinning else None)
        return tuple(
            (int(missing[i] + 1), int(paid[i]))
            for i in np.flatnonzero(paid > caps[missing])
        )

    def reduce(menus):
        changed = True
        while changed:
            changed = False
            for i, opts in menus.items():
                if not opts:
                    return
                if len(opts) == 1:
                    continue
                new = [
                    o
                    for o in opts
                    if all(
                        i == j or any(compatible(o, s) for s in other)
                        for j, other in menus.items()
                    )
                ]
                if not new:
                    return
                if len(opts) > len(new):
                    changed = True
                    menus[i] = new
        fixed = frozenset(
            a
            for f in menus.values()
            for a in set.intersection(*map(set, f))
            if a.bit_count() > 1
        )
        try:
            if assess(fixed):
                if explain:
                    print(idx, "mandatory", len(fixed), "violations", assess(fixed))
                return
        except NonLaminar:
            return
        while True:
            changed = False
            for i, opts in menus.items():
                if len(opts) <= 1:
                    continue
                new = [
                    o
                    for o in opts
                    if not assess(fixed.union(a for a in o if a.bit_count() > 1))
                ]
                if explain and len(new) < len(opts):
                    from collections import Counter

                    reasons = Counter(
                        assess(fixed.union(a for a in o if a.bit_count() > 1))
                        for o in opts
                    )
                    print(
                        idx,
                        "optional site",
                        i,
                        "kept",
                        len(new),
                        "of",
                        len(opts),
                        "failures",
                        reasons,
                    )
                if not new:
                    return
                if len(opts) > len(new):
                    changed = True
                    menus[i] = new
            if changed:
                return reduce(menus)
            return menus, fixed

    nodes = 0

    def search(menus):
        nonlocal nodes
        nodes += 1
        if nodes > expansions:
            raise OverflowError()
        reduced = reduce(menus)
        if not reduced:
            return
        menus, fixed = reduced
        if nodes == 1:
            print(
                "post",
                len(fixed),
                sum(len(f) > 1 for f in menus.values()),
                sum(map(len, menus.values())),
                flush=True,
            )
        if all(len(o) == 1 for o in menus.values()):
            return fixed
        k = max(
            (i for i in menus if len(menus[i]) > 1),
            key=lambda j: (max(len(set(o) - fixed) for o in menus[j]), -len(menus[j])),
        )
        for t in menus[k]:
            m = search({**menus, k: [t]})
            if m is not None:
                return m

    try:
        witness = search(M.copy())
        status = "sat" if witness is not None else "unsat"
    except OverflowError:
        witness = None
        status = "limit"
    print(
        idx,
        status,
        "nodes",
        nodes,
        "assess",
        assess.cache_info().misses,
        "cpu",
        round(process_time() - tic, 3),
        flush=True,
    )
    if explain:
        return
    (root / f"{idx}.closed.json").write_text(
        json.dumps(
            {
                "status": status,
                "nodes": nodes,
                "clades": sorted(witness) if witness is not None else None,
            }
        )
    )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("ids", nargs="+", type=str)
    cli.add_argument("--limit", type=int, default=300)
    cli.add_argument("--explain", action="store_true")
    a = cli.parse_args()
    for i in a.ids:
        run(a.root, i, a.limit, explain=a.explain)
