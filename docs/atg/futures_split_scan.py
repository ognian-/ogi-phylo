"""Simultaneous projected separation on the observed branch-price panel."""

import argparse
from ctypes import CDLL, c_int, c_void_p
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import encode, require
from turns_branch import load


def scan(lib, b, x, k):
    require(x.ndim == 2 and x.shape[1] == b.sites and np.all(np.isfinite(x)), "panel")
    m = len(b.rhs)
    n = len(x)
    a = b.rows
    require(a.nnz < 2**31 and m < 2**31, "CSR")
    counts = np.zeros(m, dtype=np.int64)
    worst = np.zeros(m)
    total = np.zeros(m)
    misses = np.zeros(n, dtype=np.int64)
    selection = np.full((n, k), -1, dtype=np.int32)
    prices = np.zeros((n, k))
    args = [
        np.ascontiguousarray(v, dtype=t)
        for v, t in [
            (a.indptr, np.int32),
            (a.indices, np.int32),
            (a.data, np.int64),
            (b.rhs, np.int64),
            (x.T, np.float64),
        ]
    ]
    args.extend([counts, worst, total, misses, selection, prices])
    f = CDLL(str(lib.resolve())).screen
    f.argtypes = [c_int] * 4 + [c_void_p] * len(args)
    f.restype = c_int
    require(f(m, b.sites, n, k, *[v.ctypes.data for v in args]) == 0, "screen")
    return {
        "counts": counts,
        "worst": worst,
        "total": total,
        "misses": misses,
        "choice": selection,
        "price": prices,
    }


def run(a):
    t = monotonic()
    p = np.load(a.panel)
    b, _d = load(a.prefix)
    x = p["x"]
    s = scan(a.lib, b, x, a.k)
    sel = np.unique(s["choice"])
    sel = sel[sel >= 0]
    pool = np.flatnonzero(s["counts"])
    require((s["counts"][p["ids"][p["ids"] < a.base]] == 0).all(), "active violation")
    # Archive all violations separately from the top-k union used for refits.
    np.save(a.out.with_suffix(".npy"), pool)
    np.save(a.out.with_suffix(".top.npy"), sel)
    np.savez(a.out.with_suffix(".npz"), **s)
    report = {
        "new": len(pool),
        "peak": float(s["worst"].max()),
        "top": len(sel),
        "hits": int(s["counts"].sum()),
        "leaves": len(x),
        "impacted": int(np.count_nonzero(s["misses"])),
        "time": monotonic() - t,
    }
    print(report, flush=True)
    a.out.with_suffix(".info").write_bytes(encode(report))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("lib", "prefix", "panel", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--base", type=int, default=1211872)
    cli.add_argument("--k", type=int, default=16)
    run(cli.parse_args())
