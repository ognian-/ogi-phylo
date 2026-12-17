"""Recheck the transfer forest from scratch and screen its new constraints."""

import ctypes
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import encode, require, sha
from futures_branch_roster import read_layer
from reversals_growth_check import check
from stitches_branch import output, panel, read
from turns_branch import load


def forest(lib, A, b, X, parent):
    n, m = A.shape[1], A.shape[0]
    A = A.tocsc()
    A.sum_duplicates()
    require(
        A.has_canonical_format
        and max(n, m, len(X), A.nnz, len(X) * n) < 2**31
        and A.dtype == X.dtype == b.dtype == np.int64
        and X.shape == (len(parent), n)
        and b.shape == (m,)
        and n <= 2048
        and b.min() > -1000000
        and b.max() < 1000000
        and A.data.min() > -32768
        and A.data.max() < 32768
        and X.min() >= 0
        and X.max() <= 512
        and X.sum(axis=1).max() <= 512,
        "bound",
    )
    depth = []
    for i, j in enumerate(parent):
        require(-1 <= j < i, "parent")
        depth.append(depth[j] + 1 if j >= 0 else 0)
    require(max(depth) <= 128, "depth")
    answer = np.empty(len(X), np.int32)
    ptr = [
        np.ascontiguousarray(v, dtype=t)
        for v, t in zip(
            (A.indptr, A.indices, A.data, b, X, parent, answer),
            (np.int32, np.int32, np.int16, np.int32, np.int16, np.int32, np.int32),
            strict=True,
        )
    ]
    fn = ctypes.CDLL(str(lib.resolve())).forest
    fn.restype = ctypes.c_uint64
    fn.argtypes = [ctypes.c_int] * 3 + [ctypes.c_void_p] * 7
    work = fn(n, m, len(X), *(v.ctypes.data for v in ptr))
    return answer, work


def run(a):
    s = monotonic()
    P = a.previous
    r = a.root
    meta = read(r / "walk.json")
    k = meta["seeds"]
    first = read_layer(P, "d3")[read(P / "grade.json")["d3"]]
    middle = panel([r / "full.points", r / "full.1.points"])
    files = [
        r / ("walk." + (str(i) + "." if i else "") + "points")
        for i in range((len(meta["parents"]) + 63) // 64)
    ]
    rest = panel(files)
    X = np.vstack([first, middle, rest])
    require(
        len(first) + len(middle) == k
        and len(rest) == len(meta["parents"])
        and (X[:, :667].sum(axis=1) == 253).all()
        and len(np.unique(X[:, :667], axis=0)) == len(X),
        "forest",
    )
    p = [-1] * k + meta["parents"]
    require((np.abs(rest[:, :667] - X[p[k:], :667]).sum(axis=1) == 2).all(), "edge")
    b, _ = load(r / "more")
    old = read(r / "more.info")["parent"]
    f, terms = forest(a.lib, b.rows, b.rhs, X, p)
    require(min(f) >= old, "prior miss")
    keep = f == len(b.rhs)
    print(
        "rows",
        len(b.rhs),
        "transfers",
        len(rest),
        "old accepted",
        len(X),
        "terms",
        terms,
        "time",
        monotonic() - s,
        flush=True,
    )
    t = np.loadtxt(a.anchor, dtype=np.int64)
    dist = np.maximum(X[:, :667] - t, 0).sum(axis=1)

    def hist(mask):
        keys, c = np.unique(dist[mask], return_counts=True)
        return dict(zip(keys.tolist(), c.tolist(), strict=True))

    output(r / "live", X[3:k][keep[3:k]])
    output(r / "remaining", X[k:][keep[k:]])
    rows = {
        "signed_update_terms": terms,
        "bank_rows": len(b.rhs),
        "input": hist(np.ones(len(X), bool)),
        "linear": hist(keep),
        "linear_ids": np.flatnonzero(keep).tolist(),
        "files": {path.name: sha(path.read_bytes()) for path in files},
    }
    print(rows["input"], rows["linear"], flush=True)
    for path in a.cases:
        proof = check(a.previous.parent / "split/final/source.pb", path)
        for i in np.flatnonzero(keep):
            if proof(X[i].tolist()):
                keep[i] = False
        rows[path.name] = hist(keep)
        print(path.name, rows[path.name], flush=True)
    rows["offline_ids"] = np.flatnonzero(keep).tolist()
    (r / "recheck.json").write_bytes(encode(rows))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for key in ("lib", "anchor", "root", "previous"):
        cli.add_argument(key, type=Path)
    cli.add_argument("cases", type=Path, nargs="*")
    run(cli.parse_args())
