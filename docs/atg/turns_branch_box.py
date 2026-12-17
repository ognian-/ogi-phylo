"""Look for integer assignments inside the coordinate envelope of selected prices."""

import argparse
import warnings
from pathlib import Path
from time import monotonic

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from construct_records_bank import decode, wire
from scipy.optimize import Bounds, LinearConstraint, milp
from turns_branch import load


def fit(a):
    t = monotonic()
    b, d = load(a.prefix)
    pr = Projection(b)
    x = d["x"][:667]
    raw = [x]
    for path in a.panels:
        if path.suffix == ".npz":
            raw.extend(np.load(path)["x"][:, :667])
        else:
            raw.extend(decode(path.read_bytes(), b"POINTS2")[:, :667])
    lo = np.floor(np.min(raw, axis=0) + 1e-6).astype(np.int64)
    hi = np.ceil(np.max(raw, axis=0) - 1e-6).astype(np.int64)
    require(lo.min() >= 0 and np.all(lo <= hi), "invalid envelope")
    free = np.flatnonzero(lo < hi)
    shift = 627 - 375 - lo.sum()
    print("free", len(free), "budget", shift, flush=True)
    b2 = pr.bank
    m = b2.rows[:, free]
    rhs = b2.rhs - b2.rows @ lo
    start = pr.start(d)
    ids = np.unique(np.r_[start["active"], np.flatnonzero(rhs > 0)[: a.add]])
    logs = []
    for step in range(100):
        duration = monotonic() - t
        if duration >= a.seconds:
            break
        cap = hi[free] - lo[free]
        cost = np.zeros(len(free))
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            res = milp(
                cost,
                integrality=1,
                bounds=Bounds(np.zeros_like(cap), cap),
                constraints=[
                    LinearConstraint(m[ids], rhs[ids], np.inf),
                    LinearConstraint(np.ones_like(cap), shift, shift),
                ],
                options={"threads": 1, "time_limit": a.seconds - duration},
            )
        record = {
            "status": res.status,
            "rows": len(ids),
            "seconds": round(monotonic() - t, 3),
        }
        logs.append(record)
        if res.x is None:
            print("unresolved", record, flush=True)
            break
        q = np.rint(res.x).astype(np.int64)
        require(shift == q.sum() and (q >= 0).all() and (q <= cap).all(), "proposal")
        gap = rhs - m @ q
        hits = np.flatnonzero(gap > 0)
        record["misses"] = len(hits)
        print(record, flush=True)
        if not len(hits):
            p = lo.copy()
            p[free] += q
            winner = pr.lift(p[None, :])
            require(b.verify(winner)[0] == 627, "replacement")
            a.out.with_suffix(".point").write_bytes(wire(winner))
            break
        require(np.max(gap[ids]) <= 0, "inconsistent solve")
        # Prefer recent high-margin constraints on ties.
        hits = hits[::-1]
        ids = np.r_[ids, hits[np.argsort(-gap[hits], kind="stable")[: a.add]]]
    a.out.with_suffix(".stats").write_bytes(encode(logs))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("panels", type=Path, nargs="*")
    cli.add_argument("--add", type=int, default=128)
    cli.add_argument("--seconds", type=int, default=80)
    fit(cli.parse_args())
