"""Search exact intersections on restricted pairs of unrestricted d10 supports."""

import argparse
import ctypes as ct
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require


def price(lib, raw, q, g, p, pivots, overlap, cap):
    require(
        raw.shape == (667, 298) and q.shape == (len(p), 65) and g.shape == (len(p), 61),
        "dimensions",
    )
    fn = ct.CDLL(str(lib.resolve())).cycles
    I, P = ct.c_int, ct.c_void_p
    fn.argtypes = [P, P, I, I, I, P, P, I, P, P]
    fn.restype = I
    out = np.empty((cap, 7), dtype=np.int32)
    stats = np.zeros((2, 8), dtype=np.int64)
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    q = np.ascontiguousarray(q, dtype=np.int32)
    g = np.ascontiguousarray(g, dtype=np.int16)
    p = np.ascontiguousarray(p, dtype=float)
    n = fn(
        raw.ctypes.data,
        q.ctypes.data,
        len(q),
        pivots,
        int(overlap),
        g.ctypes.data,
        p.ctypes.data,
        cap,
        out.ctypes.data,
        stats.ctypes.data,
    )
    require(0 <= n <= cap, "pricing")
    return out[:n], stats


def run(a):
    d = np.load(a.root / "inputs.npz")
    q, p, g = d["packed"], d["p"], d["g"]
    mask = g.min(axis=1) <= a.slack
    rng = np.random.default_rng(a.seed)
    if a.method == "lp":
        order = np.flatnonzero(p <= 1e-6)
    if a.method == "low":
        order = np.flatnonzero(mask & (q[:, 0] <= a.width))
    if a.method == "random":
        order = rng.choice(np.flatnonzero(mask), size=a.n, replace=False)
    if a.method == "mixed":
        first = np.flatnonzero((d["paid"] > 1e-6) | (q[:, 0] == 1))
        order = np.r_[
            first,
            rng.choice(
                np.flatnonzero(mask & ~np.isin(np.arange(len(p)), first)),
                size=a.n,
                replace=False,
            ),
        ]
    if a.method == "tight":
        first = np.flatnonzero((g.max(axis=1) == 0) & (q[:, 0] <= a.width))
        order = np.r_[
            first,
            rng.choice(
                np.flatnonzero(mask & ~np.isin(np.arange(len(p)), first)),
                size=a.n,
                replace=False,
            ),
        ]
    n = min(len(order), a.pivots)
    print("scan", len(order), n, flush=True)
    t = monotonic()
    hits, stats = price(
        a.root / "cycle.so", d["raw"], q[order], g[order], p[order], n, a.overlap, a.cap
    )
    hits[:, :2] = order[hits[:, :2]]
    print("priced", monotonic() - t, len(hits), stats.tolist(), flush=True)
    print("head", hits[:8], flush=True)
    np.savez(a.root / (a.name + ".npz"), hits=hits, stats=stats, order=order, n=n)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("name")
    cli.add_argument("method", choices=["lp", "low", "random", "mixed", "tight"])
    cli.add_argument("--width", type=int, default=5)
    cli.add_argument("--cap", type=int, default=100000)
    cli.add_argument("--n", type=int, default=5000)
    cli.add_argument("--slack", type=int, default=0)
    cli.add_argument("--seed", type=int, default=42)
    cli.add_argument("--pivots", type=int, default=1000000)
    cli.add_argument("--overlap", action="store_true")
    run(cli.parse_args())
