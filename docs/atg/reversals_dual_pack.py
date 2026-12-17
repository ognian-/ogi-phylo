"""Pack disjoint paths forced by convex word classes on a common tree."""

import ctypes
import json
import os
import sys
import time
from pathlib import Path

import numpy as np
from reversals_dual_premises import context


def pack(b, raw, p, caps, ids, lib, query):
    d = ctypes.CDLL(str(lib.resolve()))
    P, I = ctypes.c_void_p, ctypes.c_int
    f = d.pack
    f.argtypes = [P, I, P, P, I, P, P, I, P, P, P, P, P, I]
    caps = caps.astype(np.int32)
    assert caps.max() < 149
    query = np.ascontiguousarray(query, dtype=np.int32)
    out = np.zeros((len(query), 4), np.int32)
    witness = np.zeros((len(query), 298), np.int32)
    stats = np.zeros(6, np.int32)
    n = f(
        raw.ctypes.data,
        len(b.B),
        b.offsets.ctypes.data,
        b.sites.ctypes.data,
        len(ids),
        ids.ctypes.data,
        p.ctypes.data,
        len(query),
        query.ctypes.data,
        caps.ctypes.data,
        out.ctypes.data,
        witness.ctypes.data,
        stats.ctypes.data,
        5,
    )
    if n:
        raise ValueError(n)
    return out, witness, stats


def run(z, w, simple=False):
    raw = np.ascontiguousarray(np.load(w / "dual/base.npz")["raw"], dtype=np.uint8)
    t = time.process_time()
    b = context({tuple(k): v for k, v in json.loads((z / "premises").read_bytes())})
    for i in [0, 1, 2]:
        d = np.load(z / f"prem{i}.npz")
        p = d["p"]
        caps = d["caps"]
        size = np.array([len(np.unique(v)) for v in p])
        known = np.flatnonzero((caps == size) & (size > 1))
        query = np.flatnonzero((caps < size) & (caps > 1))
        ids = np.r_[-known - 1, d["active"]].astype(np.int32)
        if simple:
            ids = np.r_[
                -np.flatnonzero((caps == raw.max(1) + 1) & (caps > 1)) - 1, d["active"]
            ].astype(np.int32)
            p = raw.astype(np.int32)
            query = np.array([542])
        score, witness, stats = pack(b, raw, p, caps, ids, z / "pack.so", query)
        print(
            i,
            len(known),
            len(ids),
            stats.tolist(),
            time.process_time() - t,
            "hits",
            query[score[:, 3] > 0].tolist(),
            flush=True,
        )
        np.savez(
            z / (("simple" if simple else "pack") + f"{i}.npz"),
            score=score,
            witness=witness,
            stats=stats,
            query=query,
        )


if __name__ == "__main__":
    run(Path(os.environ["Z"]), Path(os.environ["W"]), len(sys.argv) > 1)
