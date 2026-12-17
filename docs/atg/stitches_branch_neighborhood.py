"""Enumerate E=0 and E=1 exactly around the historical 629 site vector."""

import argparse
from pathlib import Path

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from preserve_branch import bi
from repairs_branch import read
from repairs_branch_moves import moves
from stitches_branch import output
from turns_branch import load


def enumerate_once(so, A, B, t):
    # Every candidate subtracts one unit at i, then one at j>=i and
    # restores one at k, allowing cancellation to include E=0.
    A = A.copy()
    A.sum_duplicates()
    A.sort_indices()
    require(A.nnz < 2**31 and A.data.max() < 10**6 and A.data.min() >= 0, "range")
    A.indices = A.indices.astype(np.int32)
    A.indptr = A.indptr.astype(np.int32)
    seen = {}
    for i in np.flatnonzero(t):
        p = t.copy()
        p[i] -= 1
        mask = moves(so, A, A @ p - B, p)
        for j, k in np.argwhere(mask[i:]):
            x = p.copy()
            x[j + i] -= 1
            x[k] += 1
            seen[x.tobytes()] = x
    return np.array(list(seen.values()), dtype=np.int64).reshape(-1, len(t))


def run(a):
    t = np.loadtxt(a.anchor, dtype=np.int64)
    require(min(t) >= 0 and t.shape == (667,) and int(t.sum()) == 254, "tree")
    b, d = load(a.prefix)
    pr = Projection(b)
    rows = pr.bank.rows
    rhs = pr.bank.rhs
    ids = np.unique(
        np.r_[
            sorted(bi.terms(read(a.tree))),
            pr.start(d)["active"],
            np.arange(1210600, len(b.rhs)),
        ]
    )
    pts = enumerate_once(a.so, rows[ids], rhs[ids], t)
    print("subset", len(ids), len(pts), flush=True)
    # Intersect response on rows where dropping at most two can matter.
    gap = rows @ t - rhs
    require(gap.min() >= 0, "tree violates a projection")
    keep = np.flatnonzero(gap < 2 * rows.max(axis=1).toarray().ravel())
    print("nontrivial", len(keep), flush=True)
    for k in range(0, len(keep), 4096):
        part = keep[k : k + 4096]
        if len(pts) == 0:
            break
        pts = pts[(rows[part] @ pts.T >= rhs[part, None]).all(axis=0)]
    print("projected", len(pts), flush=True)
    if len(pts):
        full = np.vstack([pr.lift(pts[k : k + 6]) for k in range(0, len(pts), 6)])
        require((pts.sum(axis=1) == 253).all() and (pts >= 0).all(), "score")
        output(a.out, full)
    stats = []
    for p in pts:
        x = p - t
        stats.append([[i + 1, int(v)] for i, v in enumerate(x) if v])
    a.out.with_suffix(".json").write_bytes(encode(stats))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("prefix", "anchor", "tree", "so", "out"):
        cli.add_argument(key, type=Path)
    run(cli.parse_args())
