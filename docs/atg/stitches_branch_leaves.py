"""Refit exact split leaves with inherited-only and added responder rows."""

import argparse
from collections import Counter
from pathlib import Path
from time import monotonic

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from preserve_branch import bi
from repairs_branch import read
from repairs_branch_boxes import Pass, leaf_value
from turns_branch import load


def target(tree, x):
    seen = Counter()
    for p in x:
        node = tree
        route = ""
        while type(node[0]) is int:
            bit = int(p[node[0]] > node[1])
            node = node[2 + bit]
            route += "LR"[bit]
        seen[route] += 1
    return seen


def run(a):
    t = monotonic()
    tree = read(a.previous)
    base = a.start
    b, _ = load(a.prefix)
    pr = Projection(b)
    prior = np.array(sorted(bi.terms(tree)), dtype=int)
    require(max(prior) < base, "prior support")
    ids = pr.start({"active": prior, "y": np.ones(len(prior))})["active"]
    old = Pass(pr, ids, base, base)
    extra = Pass(pr, ids, base, len(b.rhs))
    print("basis", len(ids), len(b.rhs) - base, flush=True)
    stats = []
    prices = []
    rebalanced = []
    hits = np.zeros(len(b.rhs) - base, dtype=int)
    reference = sorted(bi.assess(b, 627, tree), key=lambda p: (p["n"], p["route"]))
    sample = {
        reference[i]["route"]
        for i in np.linspace(0, len(reference) - 1, a.sample, dtype=int)
    }
    from stitches_branch import panel

    seen = target(tree, panel(a.points))
    sample.update(seen)
    print("routes", len(sample), dict(seen), flush=True)

    def visit(node, path, bounds):
        if type(node[0]) is int:
            i, k, left, right = node
            return [
                i,
                k,
                visit(left, path + "L", bounds + [(i, k, True)]),
                visit(right, path + "R", bounds + [(i, k, False)]),
            ]
        if path not in sample:
            return node
        o, x, before = old.fit(bounds)
        v, q, m = extra.fit(bounds)
        deps = [j for j, n in m if base <= j < len(b.rhs)]
        hits[np.array(deps, dtype=int) - base] += 1
        # The 628 exclusion question needs a cap of 253. Re-evaluate the
        # same dual combinations on that larger box with exact arithmetic.
        lo = np.zeros(667, dtype=np.int64)
        hi = np.full(667, 253, dtype=np.int64)
        for i, k, left in bounds:
            if left:
                hi[i] = min(k, hi[i])
            else:
                lo[i] = max(k + 1, lo[i])
        stats.append(
            {
                "route": path,
                "prior": o,
                "augmented": v,
                "count": len(deps),
                "before_at_253": leaf_value(pr.bank, before, lo, hi),
                "after_at_253": leaf_value(pr.bank, m, lo, hi),
                "points": seen[path],
            }
        )
        prices.append(x)
        rebalanced.append(q)
        if len(stats) % 8 == 0:
            print(
                "leaves",
                len(stats),
                extra.count,
                "new",
                np.sum(hits > 0),
                "seconds",
                round(monotonic() - t, 2),
                flush=True,
            )
        return pr.expand(m)

    solved = visit(tree, "", [])
    require(
        len(stats) == len(sample)
        and min(min(p["prior"], p["augmented"]) for p in stats) > 627 * bi.UNIT,
        "floor",
    )
    leaves = bi.assess(b, 627, solved)
    require(
        [p["n"] for p in leaves if p["route"] in sample]
        == [p["augmented"] for p in stats],
        "expanded",
    )
    require(
        all(p["after_at_253"] <= 628 * bi.UNIT for p in stats if p["points"]),
        "contradiction",
    )
    margins = np.array([p["augmented"] - p["prior"] for p in stats]) / bi.UNIT
    report = {
        "prior_count": old.count,
        "new_count": extra.count,
        "changed": int(np.sum(margins > 1e-6)),
        "average": float(np.mean(margins)),
        "median": float(np.median(margins)),
        "max": float(margins.max()),
        "min": float(margins.min()),
        "paid": int(np.sum(hits > 0)),
        "minimum": min(p["augmented"] for p in stats),
        "before_high": sum(p["before_at_253"] > 628 * bi.UNIT for p in stats),
        "after_high": sum(p["after_at_253"] > 628 * bi.UNIT for p in stats),
    }
    print(report, flush=True)
    a.out.with_suffix(".tree").write_bytes(encode(solved))
    a.out.with_suffix(".info").write_bytes(
        encode({"report": report, "basis": len(ids), "scores": stats})
    )
    np.savez(a.out.with_suffix(".npz"), old=prices, x=rebalanced, hits=hits)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("previous", "prefix", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("points", type=Path, nargs="+")
    cli.add_argument("--sample", type=int, default=64)
    cli.add_argument("--start", type=int, default=1210600)
    run(cli.parse_args())
