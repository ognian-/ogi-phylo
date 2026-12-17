"""Screen indexed d10 projections against a panel of exact excess vectors."""

import argparse
import ctypes
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import Bank, decode
from cursors_dual_reprice import clean_rows, pack
from scipy import sparse


def screen(raw, rows, lib, cap=2000000):
    require(
        raw.shape == (667, 298)
        and raw.min() >= 0
        and raw.max() < 4
        and rows.shape[1:] == (65,)
        and 0 < cap <= np.iinfo(np.int32).max,
        "d10 inputs",
    )
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    rows = np.ascontiguousarray(rows, dtype=np.int32)
    result = np.empty((cap, 10), np.uint64)
    fn = ctypes.CDLL(str(lib.resolve())).quotient
    P, I = ctypes.c_void_p, ctypes.c_int
    fn.argtypes = [P, P, I, I, P, P, P]
    fn.restype = I
    hits = np.zeros(1, np.uint64)
    corners = np.empty((cap, 4), np.int32)
    n = fn(
        raw.ctypes.data,
        rows.ctypes.data,
        len(rows),
        cap,
        result.ctypes.data,
        hits.ctypes.data,
        corners.ctypes.data,
    )
    require(n >= 0 and hits[0] <= cap, "capacity exceeded")
    return n, corners[: int(hits[0])]


def data(start, points):
    d = np.load(start.with_suffix(".npz"))
    b = Bank(667, 375, sparse.load_npz(start.with_suffix(".csr.npz")), d["B"], {})
    pts = decode(points.read_bytes(), b"POINTS2")
    require(np.all(b.verify(pts) == 627), "bad panel")
    return b, pts, d["x"]


def run(a):
    t = monotonic()
    b, pts, x = data(a.start, a.points)
    raw = np.load(a.raw)["raw"]
    ids = clean_rows(b, a.extent)
    gap = b.rows @ pts.T - b.rhs[:, None]
    slack = b.rows @ x - b.rhs
    for i in a.indices:
        if i == -1:
            mask = gap.min(axis=1) <= a.extra
        elif i == -2:
            mask = slack <= a.extra + 1.0e-6
        else:
            mask = gap[:, i] <= a.extra
        choices = ids[mask[ids]]
        print("start", i, len(choices), round(monotonic() - t, 2), flush=True)
        n, corners = screen(raw, pack(b.rows, choices), a.lib)
        unique = np.unique(corners, axis=0)
        print(
            "finish",
            i,
            n,
            len(corners),
            len(unique),
            round(monotonic() - t, 2),
            flush=True,
        )
        np.savez(
            str(a.out) + str(i) + ".npz",
            ids=choices,
            corners=unique,
            n=n,
            count=len(corners),
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ["start", "raw", "points", "lib", "out"]:
        p.add_argument(name, type=Path)
    p.add_argument("--indices", nargs="+", type=int, default=[-1])
    p.add_argument("--extent", type=int, default=876707)
    p.add_argument("--extra", type=int, default=0)
    run(p.parse_args())
