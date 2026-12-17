"""Reissue improved leaf payments from independent local reoptimizations."""

import argparse
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import encode, require
from futures_split_fit import cap_value
from preserve_branch import ap, bi, pay
from repairs_branch import read
from turns_branch import load


def solve(b, ids, bounds):
    """Cold sparse LP with the inherited paid rows. Retain all occurrence columns."""
    h = ap.model(b)
    ap.add(h, b.rows[ids], b.rhs[ids])
    lo = np.zeros(b.columns)
    hi = np.full(b.columns, 252.0)
    for j, k, left in bounds:
        if left:
            hi[j] = k
        else:
            lo[j] = k + 1
    require(
        int(h.changeColsBounds(b.columns, np.arange(b.columns, dtype=np.int32), lo, hi))
        == 0,
        "bounds",
    )
    _, x, y = ap.solve(h, b)
    return pay(ids, y), x, h.getInfo().simplex_iteration_count


def run(a):
    t = monotonic()
    tree = read(a.previous)
    join = read(a.join) if a.join else None
    b, _d = load(a.prefix)
    p = np.load(a.panel)
    x = p["x"]
    routes = p["routes"].tolist()
    require(x.shape == (len(routes), 667), "panel")
    start = a.start
    require(b.rows[start:, 667:].nnz == 0, "site additions")
    rows = b.rows[start:, :667].astype(float)
    rhs = b.rhs[start:]
    solver_ids = np.array(sorted(bi.terms(tree)), dtype=int)
    require(max(solver_ids) < start, "parent")
    stats = []
    prices = []

    def visit(node, path, bounds, donor):
        if donor is not None:
            require((type(node[0]) is int) == (type(donor[0]) is int), "matching tree")
        if type(node[0]) is int:
            i, k, left, right = node
            require(donor is None or donor[:2] == [i, k], "matching split")
            return [
                i,
                k,
                visit(
                    left,
                    path + "L",
                    bounds + [(i, k, True)],
                    donor[2] if donor else None,
                ),
                visit(
                    right,
                    path + "R",
                    bounds + [(i, k, False)],
                    donor[3] if donor else None,
                ),
            ]
        j = len(stats)
        require(routes[j] == path, "route")
        before = cap_value(b, node, bounds, 252)
        before_hi = cap_value(b, node, bounds, 253)
        gap = rhs - rows @ x[j]
        hits = np.flatnonzero(gap > 1e-6)
        order = hits[np.argsort(-gap[hits], kind="stable")[: a.k]] + start
        inherited = np.array([i for i, n in node])
        ids = np.union1d(inherited, order)
        lifted = node
        v, after_hi = before, before_hi
        pivots = 0
        q = x[j]
        alt = None
        if donor is not None:
            extra = np.array([i for i, n in donor])
            ids = np.union1d(ids, extra)
            high = cap_value(b, donor, bounds, 253)
            alt = cap_value(b, donor, bounds, 252)
            if high >= before_hi and alt >= before:
                v, after_hi, lifted = alt, high, donor
        if len(hits) or donor is not None:
            trial, q, pivots = solve(b, ids, bounds)
            h = cap_value(b, trial, bounds, 253)
            l = cap_value(b, trial, bounds, 252)
            if h >= after_hi and l >= v:
                v, after_hi, lifted = l, h, trial
        stats.append(
            {
                "route": path,
                "prior": before,
                "trial": v,
                "high": after_hi,
                "prior_high": before_hi,
                "kept": lifted is node,
                "donor": alt,
                "pivots": pivots,
                "hits": len(hits),
                "paid": sum(i >= start for i, n in lifted),
            }
        )
        prices.append(q[:667])
        if len(stats) % 32 == 0:
            print(
                "leaves",
                len(stats),
                "time",
                monotonic() - t,
                "paid",
                sum(s["paid"] for s in stats),
                flush=True,
            )
        return lifted

    solved = visit(tree, "", [], join)
    leaves = bi.assess(b, 627, solved)
    require([p["n"] for p in leaves] == [p["trial"] for p in stats], "expanded")
    report = {
        "rows": len(b.rhs),
        "paid": len(bi.terms(solved)),
        "added": len(bi.terms(solved) - set(solver_ids)),
        "seconds": monotonic() - t,
        "pivots": sum(s["pivots"] for s in stats),
        "hit_leaves": sum(s["hits"] > 0 for s in stats),
    }
    for lo, hi in [("prior", "trial"), ("prior_high", "high")]:
        u = np.array([p[lo] for p in stats])
        v = np.array([p[hi] for p in stats])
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
    if join is not None:
        delta = (
            np.array([p["trial"] - max(p["prior"], p["donor"]) for p in stats])
            / bi.UNIT
        )
        report["over_both"] = {
            "better": int((delta > 1e-6).sum()),
            "min": float(delta.min()),
            "max": float(delta.max()),
            "average": float(delta.mean()),
        }
    print(report, flush=True)
    a.out.with_suffix(".tree").write_bytes(encode(solved))
    a.out.with_suffix(".info").write_bytes(encode({"report": report, "scores": stats}))
    np.savez(a.out.with_suffix(".npz"), x=prices, routes=routes)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("previous", "panel", "prefix", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--start", type=int, default=1211872)
    cli.add_argument("--k", type=int, default=96)
    cli.add_argument("--join", type=Path)
    run(cli.parse_args())
