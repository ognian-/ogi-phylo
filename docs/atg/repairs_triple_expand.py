"""Reprice every pair of distinct compressed label patterns."""

import argparse
import ctypes
from pathlib import Path

import active_parity as ap
import numpy as np
import reach_records as rr
from construct_records import require
from repairs_triple_data import Bank
from repairs_triple_scan import projector


def scan(a):
    b = Bank(a.base)
    groups, index = np.unique(b.groups, return_index=True)
    require(np.array_equal(groups, np.arange(len(groups))), "group ordering")
    n = min(len(index), a.prefix)
    require(n > 1, "prefix")
    u = np.zeros((n, 65), dtype=np.int32)
    for i, j in enumerate(index[:n]):
        s = b.sites[j]
        u[i, 0] = len(s)
        u[i, 1 : len(s) + 1] = s
    f = ctypes.CDLL(str(a.library.resolve())).ranks
    f.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p]
    m = np.memmap(
        a.out, mode="r" if a.read else "w+", shape=(n * (n - 1) // 2,), dtype=np.uint8
    )
    raw = np.array(
        rr.columns(*rr.data(ap.inputs(a.base.resolve().parents[2]) / "source.pb")),
        dtype=np.uint8,
    )
    if not a.read:
        require(f(raw.ctypes.data, u.ctypes.data, n, m.ctypes.data) == 0, "scan")
    m.flush()
    edges = b.edges[(b.groups[b.edges[:, :2]] < n).all(axis=1)]
    i, j = np.sort(b.groups[edges[:, :2]].astype(np.int64), axis=1).T
    require((j > i).all(), "positive edge")
    w = m[j * (j - 1) // 2 + i]
    require((w >= edges[:, 2]).all(), "prior edge underpriced")
    print(
        "lifted",
        np.sum(w > edges[:, 2]),
        "positive",
        np.count_nonzero(m),
        "max",
        int(m.max()),
        flush=True,
    )
    if a.check:
        r = projector(a.check, b.labels)(edges[:, [0, 1, 1]])
        require((w == r).all(), "edge mismatch")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--read", action="store_true")
    cli.add_argument("--prefix", type=int, default=30720)
    cli.add_argument("--check", type=Path)
    scan(cli.parse_args())
