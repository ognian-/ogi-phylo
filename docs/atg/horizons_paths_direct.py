"""Price a new set of disjoint heterogeneous paths against each fractional or integer guide."""

import argparse
import ctypes
import json
import time
from pathlib import Path

import numpy as np
from horizons_paths import Bank, claim, export, require
from reversals_growth_multisite import short
from stitches_branch import panel


def target(f):
    if f.suffix == ".npz":
        return np.atleast_2d(np.load(f)["x"])[:, :667]
    return panel([f])[:, :667]


def packs(b, ids, keys, need, menus, fuel):
    ids = np.ascontiguousarray(ids, dtype=np.int32)
    keys = np.ascontiguousarray(keys, dtype=np.int32)
    need = np.ascontiguousarray(need, dtype=np.int32)
    offsets = np.cumsum([0] + [len(menus[j]) for j in keys], dtype=np.int32)
    pairs = np.ascontiguousarray(np.vstack([menus[j] for j in keys]), dtype=np.int32)
    out = np.zeros((len(keys), 32, 2), np.int32)
    status = np.zeros(len(keys), np.int32)
    f = b.lib.packs
    I, P = ctypes.c_int, ctypes.c_void_p
    f.argtypes = [P, I, P, I, P, P, P, P, I, P, P]
    value = f(
        b.handle,
        len(ids),
        ids.ctypes.data,
        len(keys),
        keys.ctypes.data,
        need.ctypes.data,
        offsets.ctypes.data,
        pairs.ctypes.data,
        fuel,
        status.ctypes.data,
        out.ctypes.data,
    )
    require(value >= 0, f"packing error {value}")
    found = {
        int(j): out[i, : need[i]].tolist() for i, j in enumerate(keys) if status[i] > 0
    }
    return found, value, int((status < 0).sum())


def setup(b, number, eligible):
    raw = b.raw
    dist = np.array([np.sum(raw != raw[:, i, None], axis=0) for i in range(298)])
    return {int(j): short(raw, dist, j, number) for j in eligible}


def price(q, x):
    return float(q["rhs"] - sum(c * x[i] for i, c in q["terms"]))


def run(a):
    t = time.process_time()
    z = a.out
    b = Bank(a.prior / "branch/issued", z / "direct.so")
    x = target(a.input)[: a.limit]
    t0 = np.loadtxt(a.anchor, dtype=int)
    floor = b.raw.max(1).astype(int)
    eligible = np.flatnonzero(
        (floor > 0) & ((x < t0 - 1e-6).any(0) | (x > 1e-6).any(0))
    )
    if a.only:
        eligible = np.array([j - 1 for j in a.only])
    menus = setup(b, a.neighbors, eligible)
    print("start", len(x), len(eligible), time.process_time() - t, flush=True)
    records = []
    history = []
    seen = set()
    for i, c in enumerate(x):
        gap = b.gap(c)
        chosen = eligible[((c < t0 - 1e-6) | (c > 1e-6))[eligible]]
        if a.only:
            chosen = eligible
        keys = np.array(sorted(chosen, key=lambda j: (c[j] - t0[j], j)))
        if a.sites:
            keys = keys[: a.sites]
        for threshold in a.slack:
            ids = np.flatnonzero((gap <= threshold + 1e-7) & (gap >= -1e-6))
            ids = ids[
                np.lexsort((ids, b.width[ids], np.maximum(0, np.round(gap[ids], 6))))
            ]
            values, visited, failed = packs(
                b,
                ids,
                keys,
                np.floor(c[keys] + floor[keys] + 1e-7).astype(int) + 1,
                menus,
                a.fuel,
            )
            counter = 0
            best = None
            for s, p in values.items():
                core, _, _ = b.minimal(p, ids, False)
                require(len(core) > 0, "independent check")
                q = claim(b.rows, b.raw, core, 0, i, s, p)
                r = price(q, c)
                best = max(best if best is not None else r, r)
                marker = (q["rhs"], tuple(q["terms"]))
                if marker in seen:
                    continue
                if r > 1e-6 or a.all:
                    records.append(q)
                    seen.add(marker)
                    counter += 1
            stat = {
                "i": i,
                "threshold": threshold,
                "keys": len(keys),
                "visited": visited,
                "expired": failed,
                "found": len(values),
                "added": counter,
                "total": len(records),
                "best": best,
                "cpu": time.process_time() - t,
            }
            print(stat, flush=True)
            history.append(stat)
            export(z, a.name, records, b.index)
            (z / (a.name + ".log.json")).write_text(json.dumps(history))
    b.close()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for k in ("prior", "out", "anchor", "input"):
        p.add_argument(k, type=Path)
    p.add_argument("name")
    p.add_argument("--neighbors", type=int, default=3)
    p.add_argument("--only", type=int, nargs="+")
    p.add_argument("--sites", type=int, default=0)
    p.add_argument("--limit", type=int, default=1000)
    p.add_argument("--fuel", type=int, default=2000)
    p.add_argument("--all", action="store_true")
    p.add_argument("--slack", type=float, nargs="+", default=[0.0])
    run(p.parse_args())
