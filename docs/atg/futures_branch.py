"""Exact d10 enumeration at distance two, three or a restricted fourth layer."""

import argparse
import ctypes
from pathlib import Path
from time import monotonic

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require, sha
from turns_branch import load


def layer(lib, A, slack, t, cap=50000, budget=512, degree=2, domain=None):
    require(
        A.ndim == 2
        and 0 < A.shape[0] <= 1024
        and A.shape[1] <= 3000000
        and 1 <= budget <= 512
        and 1 <= cap <= 500000,
        "work profile",
    )
    require(t.dtype == slack.dtype == np.int64, "integer domain")
    m, n = A.shape
    require(
        A.dtype == np.uint8
        and A.flags.c_contiguous
        and t.shape == (m,)
        and slack.shape == (n,)
        and min(t) >= 0
        and max(t) < 256
        and slack.min(initial=0) >= 0
        and slack.max(initial=0) < 2**30,
        "raw domain",
    )
    x = np.ascontiguousarray(t, dtype=np.int32)
    g = np.ascontiguousarray(slack, dtype=np.int32)
    require(degree in (2, 3, 4), "degree")
    fn = getattr(
        ctypes.CDLL(str(lib.resolve())), {2: "layer", 3: "third", 4: "fourth"}[degree]
    )
    tail = []
    if degree == 4:
        require(
            domain is not None
            and 1 <= len(domain) <= m
            and list(domain) == sorted(set(domain))
            and min(domain) >= 0
            and max(domain) < m,
            "increased sites",
        )
        domain = np.ascontiguousarray(domain, dtype=np.int32)
        tail = [len(domain), domain.ctypes.data]
    fn.restype = ctypes.c_int
    fn.argtypes = (
        [ctypes.c_int] * 2
        + [ctypes.c_void_p] * 3
        + [ctypes.c_int] * 2
        + [ctypes.c_void_p] * 3
    )
    if degree == 4:
        fn.argtypes += [ctypes.c_int, ctypes.c_void_p]
    out = np.empty((cap, degree * 2 + 1), dtype=np.int32)
    s = np.zeros(5, dtype=np.uint64)
    act = np.empty(n, dtype=np.int32)
    k = fn(
        n,
        m,
        A.ctypes.data,
        g.ctypes.data,
        x.ctypes.data,
        cap,
        budget,
        out.ctypes.data,
        s.ctypes.data,
        act.ctypes.data,
        *tail,
    )
    require(0 <= k <= cap, f"incomplete enumeration {k}")
    return out[:k], s.tolist(), act[: s[-1]]


def run(a):
    t0 = monotonic()
    t = np.loadtxt(a.anchor, dtype=np.int64)
    require(t.shape == (667,) and int(t.sum()) == 254, "anchor")
    b, _ = load(a.prefix)
    p = Projection(b)
    A = p.bank.rows
    A.sum_duplicates()
    slack = A @ t - p.bank.rhs
    require(min(slack) >= 0 and A.data.max() < 256 and A.data.min() >= 0, "nonnegative")
    ids = np.flatnonzero(slack < (a.degree + 1) * A.max(axis=1).toarray().ravel())
    ids = ids[np.argsort(A.getnnz(axis=1)[ids], kind="stable")]
    cols = np.ascontiguousarray(A[ids].T.astype(np.uint8).toarray(order="C"))
    print("input", len(ids), cols.shape, monotonic() - t0, flush=True)
    import json

    domain = (
        sorted(
            {
                i
                for k in (2, 3)
                for x in json.loads((a.out.parent / f"d{k}.json").read_bytes())["moves"]
                for i in x[:k]
            }
        )
        if a.degree == 4
        else None
    )
    if domain:
        print("restricted", len(domain), domain, flush=True)
    z, s, u = layer(a.lib, cols, slack[ids], t, degree=a.degree, domain=domain)
    print("answer", len(z), s, monotonic() - t0, flush=True)
    del cols
    report = {
        "count": len(z),
        "stats": s,
        "active": ids[u].tolist(),
        "moves": z.tolist(),
        "panels": [],
    }
    if domain is not None:
        report["domain"] = domain
    if len(z):
        x = np.tile(t, (len(z), 1))
        for j in range(2 * a.degree + 1):
            x[np.arange(len(z)), z[:, j]] += 1 if j < a.degree else -1
        require(
            np.min(x) >= 0
            and (x.sum(axis=1) == 253).all()
            and (np.maximum(x - t, 0).sum(axis=1) == a.degree).all()
            and len(np.unique(x, axis=0)) == len(x),
            "candidate",
        )
        for k in range(0, len(x), 64):
            fn = a.out.with_suffix(f".{k // 64}.points" if k else ".points")
            part = np.vstack(
                [
                    p.lift(x[j : min(j + 6, k + 64)])
                    for j in range(k, min(k + 64, len(x)), 6)
                ]
            )
            from construct_records_bank import wire

            raw = wire(part)
            fn.write_bytes(raw)
            report["panels"].append([fn.name, sha(raw)])
            print("checked", k, len(part), monotonic() - t0, flush=True)
    a.out.with_suffix(".json").write_bytes(encode(report))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("lib", "prefix", "anchor", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--degree", type=int, default=2)
    run(cli.parse_args())
