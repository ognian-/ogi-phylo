"""Find new violations by crossing near-binding edited projections from different operands."""

import ctypes
import json
import time

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from foundry_face import require
from stitches_dual_basis import anchors, cli


def bank(folder, names, x, cap):
    known = {}
    for name in names:
        z = np.load(folder / (name + ".npz"))
        keys = json.loads((folder / (name + ".keys")).read_bytes())
        M = incidence(keys, 667)
        cost = z["B"]
        fee = M @ x.T - cost[:, None]
        for j in np.flatnonzero(fee.min(1) <= cap):
            key = tuple(keys[j])
            require(
                known.setdefault(key, int(cost[j])) == int(cost[j]), "operand debit"
            )
    keys = sorted(known)
    M = incidence(keys, 667)
    B = np.array([known[k] for k in keys], np.int64)
    Q = M @ x.T - B[:, None]
    return keys, B, Q


def pair(library, raw, keys, q, left, threshold, capacity=6000000):
    f = ctypes.CDLL(str(library.resolve())).screen
    I, P = ctypes.c_int, ctypes.c_void_p
    f.argtypes = [P, P, P, I, I, I, I, I, P, P]
    f.restype = I
    obs = np.ascontiguousarray(raw, np.uint8)
    words = np.zeros((len(keys), 65), np.int32)
    for i, k in enumerate(keys):
        words[i, : len(k) + 1] = [len(k), *k]
    gap = np.ascontiguousarray(q, np.int16)
    out = np.empty((capacity, 4), np.int32)
    stats = np.zeros(4, np.int64)
    require(
        obs.shape == (667, 298)
        and obs.max() <= 3
        and len(keys) == len(q)
        and q.max() < 2000
        and q.min() >= 0,
        "shape",
    )
    n = f(
        obs.ctypes.data,
        words.ctypes.data,
        gap.ctypes.data,
        len(keys),
        left,
        threshold,
        q.shape[1],
        capacity,
        out.ctypes.data,
        stats.ctypes.data,
    )
    require(n >= 0 and n == stats[2], "enumeration or cap")
    return out[:n].copy(), stats


def records(out, keys, B):
    return [[[keys[i], keys[j]], [int(B[i]), int(B[j])], int(r)] for i, j, r, t in out]


def run(a):
    t = time.process_time()
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    x = anchors(a.folder)[2]
    keys, B, q = bank(a.folder, a.banks, x, a.cap)
    idx = np.argsort(q.min(1), kind="stable")
    keys = [keys[i] for i in idx]
    B = B[idx]
    q = q[idx]
    left = int((q.min(1) <= a.left).sum())
    if a.left >= a.cap:
        left = len(keys)
    print(
        "depth",
        len(keys),
        left,
        np.bincount(q.min(1)).tolist(),
        time.process_time() - t,
        flush=True,
    )
    save(a.folder / (a.name + ".support"), keys)
    edges, stats = pair(a.folder / "pairs.so", raw, keys, q, left, a.threshold)
    np.savez(a.folder / (a.name + ".edges.npz"), edges=edges, B=B, q=q)
    hit = edges[edges[:, 3] > 0]
    save(a.folder / (a.name + ".json"), records(hit, keys, B))
    allhits = np.zeros(len(x), bool)
    for i, j, r, t0 in hit:
        allhits |= q[i] + q[j] < r
    report = {
        "count": len(keys),
        "pivots": left,
        "hits": len(hit),
        "coverage": int(allhits.sum()),
        "stats": stats.tolist(),
        "cpu": time.process_time() - t,
    }
    save(a.folder / (a.name + ".stats"), report)
    print(report, flush=True)


if __name__ == "__main__":
    p = cli()
    p.add_argument("banks", nargs="+")
    p.add_argument("--left", type=int, default=0)
    p.add_argument("--cap", type=int, default=1)
    p.add_argument("--threshold", type=int, default=0)
    run(p.parse_args())
