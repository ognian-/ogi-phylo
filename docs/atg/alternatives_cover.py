"""Price hidden connections between observed Hamming components."""

import ctypes as ct
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence, query
from memory_parity_merge import require
from preserve_growth_frontier import sparse


def packed(rows):
    out = np.zeros((len(rows), 33), dtype=np.int32)
    for i, r in enumerate(rows):
        if not 2 <= len(r) <= 32 or sorted(set(r)) != list(r):
            raise ValueError("invalid support")
        out[i, : len(r) + 1] = len(r), *r
    return out


def chart(library, raw, supports, budgets, visits=30000, arity=6):
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    q = np.ascontiguousarray(supports, dtype=np.int32)
    k = np.ascontiguousarray(budgets, dtype=np.int32)
    if raw.ndim != 2 or q.shape != (len(q), 33) or k.shape != (len(q),):
        raise ValueError("chart dimensions")
    fn = ct.CDLL(str(library.resolve())).projected_chart
    I, P = ct.c_int, ct.c_void_p
    fn.argtypes = [I, I, P, I, P, P, P, I, I]
    fn.restype = I
    ans = np.zeros((len(q), 5), dtype=np.int32)
    ok = fn(
        raw.shape[1],
        raw.shape[0],
        raw.ctypes.data,
        len(q),
        q.ctypes.data,
        k.ctypes.data,
        ans.ctypes.data,
        visits,
        arity,
    )
    require(ok, "invalid chart input")
    return ans


def inputs(a, experiment):
    import active_parity as ap
    import construct_records_bank as banks
    import reach_records as rr

    raw = np.array(
        rr.columns(*rr.data(ap.inputs(a.results) / "source.pb")), dtype=np.uint8
    )
    pts = banks.decode(a.points.read_bytes(), b"POINTS2")
    require(
        pts.shape[1] == 1441 and (pts[:, :667].sum(axis=1) == 250).all(),
        "challenge dimensions or score",
    )
    g = a.source / experiment
    d = np.load(g.with_name(experiment + "-round.npz"))
    x = d["x"]
    extras = json.loads(g.with_suffix(".json").read_text())
    n = len(np.load(g.with_suffix(".npz"))["B"])
    off = n - len(extras)
    print(
        experiment,
        "total",
        len(d["B"]),
        "offset",
        off,
        "supports",
        len(extras),
        "lp",
        375 + x[:667].sum(),
        flush=True,
    )
    require(off == 117560 and raw.shape == (667, 298), "unexpected pool")
    return raw, pts, x, extras, d["B"][off:n], off


def survey(a):
    raw, pts, x, extras, b, off = inputs(a, a.name)
    vectors = np.vstack([pts[:, :667], x[:667]])
    single = raw.max(axis=1).astype(np.int64)
    helper = a.results / "atg-active.yHXtlBEJ/parity/retest-follow/network"
    counts = np.zeros((9, 7), dtype=np.int64)
    hits = []
    started = monotonic()
    for lo in range(0, len(extras), 50000):
        keys = [row for row, v in extras[lo : lo + 50000]]
        q = packed(keys)
        r = sparse(a.work / "prices.so", raw, keys)
        prior = b[lo : lo + len(keys)]
        mat = incidence(keys, raw.shape[0])
        base = mat @ single
        gap = mat @ vectors.T - prior[:, None]
        require(gap.min() > -1.0e-6, "infeasible input")
        k = prior + base - r[:, 0] + 1
        require(np.all(k >= 0), "weaker than distinct-words floor")
        eligible = np.flatnonzero(
            (r[:, 1] >= 4) & (r[:, 1] <= 8) & (k <= 10) & (gap.min(axis=1) < 0.99999)
        )
        out = chart(a.work / "chart.so", raw, q[eligible], k[eligible], arity=a.arity)
        require(np.array_equal(out[:, :2], r[eligible, :2]), "projection mismatch")
        for m in range(4, 9):
            chosen = out[:, 1] == m
            nominate = chosen & (out[:, 2] > k[eligible])
            idx = eligible[nominate]
            counts[m] += [
                sum(chosen),
                out[chosen, 3].sum(),
                len(idx),
                sum(gap[idx, -1] < 1),
                sum(gap[idx, :-1].min(axis=1) == 0),
                sum(r[idx, 4] > 0),
                out[chosen, 4].sum(),
            ]
            for i in idx:
                hits.append(
                    {
                        "row": int(off + lo + i),
                        "sites": keys[i],
                        "n": int(r[i, 0]),
                        "m": m,
                        "k": int(k[i]),
                        "metric": list(map(int, r[i, 2:])),
                        "base": int(base[i]),
                        "debit": int(prior[i]),
                        "gap": gap[i].tolist(),
                    }
                )
        print(
            "batch",
            lo,
            len(eligible),
            "hits so far",
            len(hits),
            round(monotonic() - started, 3),
            flush=True,
        )
    print(
        "components 4..8 [checks, partial, refer, fractional, integer, old flag, visits]",
        counts[4:].tolist(),
        flush=True,
    )
    hits.sort(key=lambda t: (min(t["gap"][:-1]), -t["m"], t["row"]))
    prefix = a.work / (a.name + "-chart")
    prefix.with_suffix(".json").write_text(json.dumps(hits))
    if not hits:
        return
    got = query(helper, raw, [h["sites"] for h in hits], 300_000_000)
    wins = []
    integer = []
    for h, z in zip(hits, got, strict=True):
        h["packed"] = list(map(int, z))
        extra = int(z[2]) - h["base"] - h["debit"]
        if extra > 0:
            claim = [h["sites"], h["debit"] + extra]
            wins.append(claim)
            if min(h["gap"][:-1]) < extra:
                integer.append(claim)
                print("integer", h, flush=True)
    print(
        "packed upgrades",
        len(wins),
        "integer",
        len(integer),
        "work",
        got[:, 3].sum(),
        "total seconds",
        round(monotonic() - started, 3),
        flush=True,
    )
    prefix.with_suffix(".json").write_text(json.dumps(hits))
    for label, rows in [("network", wins), ("portal", integer)]:
        (a.work / (a.name + "-" + label + "-offers.json")).write_text(
            json.dumps(rows) + "\n"
        )


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("results", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("name")
    parser.add_argument("points", type=Path)
    parser.add_argument("--arity", type=int, default=6)
    survey(parser.parse_args())
