"""Combine projection metric, terminal contacts and LP prices on the d10 bank."""

import ctypes as ct
import json
from collections import Counter
from time import monotonic
from types import SimpleNamespace

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence, query
from foundry_parity import load


def metric(library, raw, keys):
    fn = ct.CDLL(str(library.resolve())).projected_metric
    fn.argtypes = [ct.c_int, ct.c_int, ct.c_void_p, ct.c_int, ct.c_void_p, ct.c_void_p]
    fn.restype = ct.c_int
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    rows = np.zeros((len(keys), 33), dtype=np.int32)
    for i, r in enumerate(keys):
        rows[i, : len(r) + 1] = len(r), *r
    result = np.zeros((len(keys), 5), dtype=np.int32)
    wire.require(
        fn(
            raw.shape[1],
            raw.shape[0],
            raw.ctypes.data,
            len(keys),
            rows.ctypes.data,
            result.ctypes.data,
        ),
        "invalid metric batch",
    )
    return result


def start(a):
    old = a.results / "atg-foundry.uqqJNBeF/parity"
    a.work.mkdir(parents=True, exist_ok=True)
    s, _ = load(SimpleNamespace(work=old, results=a.results, binary=a.binary), "join")
    s.a = a
    s.q = a.work
    s.proof = old
    d = np.load(old / "join-round.npz")
    s.x = d["x"]
    s.y = d["y"]
    s.act = d["active"]
    s.cuts = json.loads((old / "join-round.json").read_text())
    s.pt = banks.decode((old / "join-623.point").read_bytes(), b"POINTS2")[0]
    wire.require(len(s.B) == 251491 and len(s.cuts) == 250, "unexpected d10 baseline")
    return s


def calc(s, keys):
    est = metric(s.q / "metric.so", s.raw, keys)
    A = incidence(keys, s.bank.sites)
    base = A @ s.single
    rhs = est[:, 0] - 1 + np.maximum(est[:, 2], est[:, 3]) - base
    return est, A, base, rhs


def survey(a):
    s = start(a)
    t = monotonic()
    ids = np.array(list(s.keys))
    keys = list(s.keys.values())
    est, mat, base, rhs = calc(s, keys)
    b = s.B[ids]
    x = mat @ s.x[: s.bank.sites]
    p = mat @ s.pt[: s.bank.sites]
    print(
        "metric",
        len(keys),
        Counter(rhs - b),
        sum(rhs > x + 1e-6),
        sum(rhs > p),
        round(monotonic() - t, 2),
        flush=True,
    )
    flag = (est[:, 4] > 0) & (rhs >= b) & ((rhs + 1 > x + 1e-6) | (rhs + 1 > p))
    print("screen", sum(flag), flush=True)
    check = np.unique(
        np.r_[
            np.flatnonzero(rhs > b)[:1500],
            np.flatnonzero(flag),
            np.flatnonzero(rhs > x + 1e-6)[:1000],
        ]
    )
    if len(check):
        rows = [keys[i] for i in check]
        out = query(s.original / "network", s.raw, rows, 10000000)
        actual = out[:, 2] - base[check]
        print(
            "checked",
            len(check),
            Counter(actual - rhs[check]),
            Counter(out[:, 4]),
            round(monotonic() - t, 2),
            flush=True,
        )
        rhs[check] = np.maximum(b[check], actual)
    np.savez(s.q / "survey.npz", ids=ids, est=est, base=base, rhs=rhs)
    print(
        "total",
        sum(rhs > b),
        sum(rhs > x + 1e-6),
        sum(rhs > p),
        round(monotonic() - t, 2),
        flush=True,
    )


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("stage", choices=["survey"])
    a = cli.parse_args()
    survey(a)
