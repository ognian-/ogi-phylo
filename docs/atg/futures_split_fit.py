"""Price a frozen exhaustive split and preserve the better exact leaf payment."""

import argparse
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from construct_records_bank import Bank
from preserve_branch import bi
from repairs_branch import read
from repairs_branch_boxes import Pass
from turns_branch import load


def cap_value(b, node, bounds, cap):
    """Expand first and use full Python integers and the complete 1441 columns."""
    lo, hi = {}, {}
    for j, k, left in bounds:
        if left:
            hi[j] = k
        else:
            lo[j] = k + 1
    total = b.base * bi.UNIT
    cost = {}
    for i, n in node:
        total += int(b.rhs[i]) * int(n)
        a, z = b.rows.indptr[i : i + 2]
        for j, c in zip(b.rows.indices[a:z], b.rows.data[a:z], strict=True):
            j = int(j)
            cost[j] = cost.get(j, bi.UNIT * int(j < b.sites)) - int(c) * int(n)
    for j in lo:
        cost.setdefault(j, bi.UNIT * int(j < b.sites))
    return total + sum(
        p * (lo.get(j, 0) if p > 0 else hi.get(j, cap)) for j, p in cost.items()
    )


def run(a):
    t = monotonic()
    tree = read(a.previous)
    b, d = load(a.prefix)
    pr = Projection(b)
    prior = np.array(sorted(bi.terms(tree)), dtype=int)
    ids = pr.start({"active": prior, "y": np.ones(len(prior))})["active"]
    if a.active:
        ids = np.union1d(ids, pr.start(d)["active"])
    base = min(a.start, len(b.rhs))
    # Preserve the same working LP for the control. For the treatment
    # compact the separation pool, translating every result back to full IDs.
    mapping = np.arange(len(pr.bank.rhs))
    if a.pool:
        pool = np.load(a.pool)
        require(
            len(pool) == 0 or (pool.min() >= 0 and pool.max() < len(b.rhs)),
            "pool indices",
        )
        pool = np.setdiff1d(np.union1d(pool, np.arange(base, len(b.rhs))), ids)
        mapping = np.r_[ids, pool]
        small = Bank(b.sites, b.base, pr.bank.rows[mapping], pr.bank.rhs[mapping], {})
        solver = Pass(
            SimpleNamespace(bank=small), np.arange(len(ids)), len(ids), len(mapping)
        )
    else:
        solver = Pass(pr, ids, base, len(b.rhs))
    print("basis", len(ids), "pool", len(solver.rhs), flush=True)
    stats = []
    prices = []
    routes = []

    def checkpoint():
        tmp = a.out.with_suffix(".tmp.npz")
        np.savez(tmp, x=prices, routes=routes, ids=mapping[solver.ids])
        tmp.replace(a.out.with_suffix(".npz"))
        print(
            "leaves",
            len(stats),
            len(solver.ids),
            solver.count,
            round(monotonic() - t, 2),
            flush=True,
        )

    def visit(node, path, bounds):
        if type(node[0]) is int:
            i, k, left, right = node
            return [
                i,
                k,
                visit(left, path + "L", bounds + [(i, k, True)]),
                visit(right, path + "R", bounds + [(i, k, False)]),
            ]
        v, x, m = solver.fit(bounds)
        lifted = pr.expand([[int(mapping[i]), n] for i, n in m])
        require(v == cap_value(b, lifted, bounds, 252), "exact expansion")
        before = cap_value(b, node, bounds, 252)
        before_hi = cap_value(b, node, bounds, 253)
        after_hi = cap_value(b, lifted, bounds, 253)
        if v < before or after_hi < before_hi:
            lifted = node
        stats.append(
            {
                "route": path,
                "prior": before,
                "trial": v,
                "high": after_hi,
                "prior_high": before_hi,
                "kept": lifted is node,
            }
        )
        prices.append(x)
        routes.append(path)
        if len(stats) % 32 == 0:
            checkpoint()
        return lifted

    solved = visit(tree, "", [])
    checkpoint()
    leaves = bi.assess(b, 627, solved)
    require(len(leaves) == len(stats), "coverage")
    report = {
        "count": solver.count,
        "rows": len(b.rhs),
        "paid": len(bi.terms(solved)),
        "added": len(bi.terms(solved) - set(prior)),
        "seconds": monotonic() - t,
    }
    for lo, hi in [("prior", "trial"), ("prior_high", "high")]:
        u = np.array([p[lo] for p in stats])
        v = np.array([p[lo] if p["kept"] else p[hi] for p in stats])
        if lo == "prior":
            require(v.tolist() == [p["n"] for p in leaves], "expanded")
        delta = (v - u) / bi.UNIT
        report[hi] = {
            "floor": int(v.min()),
            "old_floor": int(u.min()),
            "better": int((delta > 1e-6).sum()),
            "average": float(delta.mean()),
            "max": float(delta.max()),
            "ceiling": int(v.max()),
            "above": int((v > 628 * bi.UNIT).sum()),
            "kept": sum(p["kept"] for p in stats),
        }
    print(report, flush=True)
    a.out.with_suffix(".tree").write_bytes(encode(solved))
    a.out.with_suffix(".info").write_bytes(encode({"report": report, "scores": stats}))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("previous", "prefix", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--start", type=int, default=1210600)
    cli.add_argument("--active", action="store_true")
    cli.add_argument("--pool", type=Path)
    run(cli.parse_args())
