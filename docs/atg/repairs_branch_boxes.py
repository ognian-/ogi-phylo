"""Refit the 467 frozen v6 leaves before and after a priced menu."""

import argparse
from collections import Counter
from pathlib import Path
from time import monotonic

import numpy as np
from alternatives_branch import Projection
from construct_records import encode, require
from preserve_branch import ap, bi, pay
from repairs_branch import read
from turns_branch import load


def leaf_value(bank, masses, lo, hi):
    # All masses are integer multiples of 1/10^11, in the nonnegative
    # relaxation after replacing occurrence rectangles by the two sums.
    ids = [i for i, n in masses]
    y = np.array([n for i, n in masses], dtype=np.int64)
    require(min(y) >= 0 and int(y.sum()) < 10**14, "mass range")
    residual = bi.UNIT - bank.rows[ids].T @ y
    return (
        bank.base * bi.UNIT
        + sum(int(bank.rhs[i]) * n for i, n in masses)
        + sum(
            int(v) * int(c)
            for v, c in zip(residual, np.where(residual < 0, hi, lo), strict=True)
        )
    )


class Pass:
    def __init__(self, pr, ids, first, last):
        self.b = b = pr.bank
        self.h = h = ap.model(b)
        h.setOptionValue("time_limit", 1500.0)
        self.ids = ids.copy()
        ap.add(h, b.rows[ids], b.rhs[ids])
        self.first = first
        self.pool = b.rows[first:last].astype(float)
        self.rhs = b.rhs[first:last]
        self.count = Counter()

    def fit(self, bounds):
        h = self.h
        lo = np.zeros(self.b.columns, dtype=np.int64)
        hi = np.full(self.b.columns, 252, dtype=np.int64)
        for i, k, left in bounds:
            if left:
                hi[i] = min(k, hi[i])
            else:
                lo[i] = max(k + 1, lo[i])
        require(
            int(
                h.changeColsBounds(
                    len(lo),
                    np.arange(len(lo), dtype=np.int32),
                    lo.astype(float),
                    hi.astype(float),
                )
            )
            == 0,
            "bounds",
        )
        for t in range(120):
            _v, x, y = ap.solve(h, self.b)
            self.count["solves"] += 1
            self.count["pivots"] += int(h.getInfo().simplex_iteration_count)
            gap = self.rhs - self.pool @ x
            miss = np.flatnonzero(gap > 1e-6)
            if not len(miss):
                masses = pay(self.ids, y)
                value = leaf_value(self.b, masses, lo, hi)
                return value, x, masses
            rank = miss[np.argsort(-gap[miss], kind="stable")[:128]] + self.first
            ap.add(h, self.b.rows[rank], self.b.rhs[rank])
            self.ids = np.r_[self.ids, rank]
        raise RuntimeError("unrestored")


def run(a):
    t = monotonic()
    tree = read(a.root / "last.tree")
    base = read(a.root / "pass6.info")["rows"]
    b, _ = load(a.prefix)
    pr = Projection(b)
    prior = np.array(sorted(bi.terms(tree)), dtype=int)
    ids = pr.start({"active": prior, "y": np.ones(len(prior))})["active"]
    old = Pass(pr, ids, base, base)
    extra = Pass(pr, ids, base, len(b.rhs))
    print("basis", len(ids), len(b.rhs) - base, flush=True)
    stats = []
    prices = []
    rebalanced = []
    hits = np.zeros(len(b.rhs) - base, dtype=int)
    reference = sorted(
        read(a.root / "last.leaves"), key=lambda row: (row["n"], row["route"])
    )
    sample = {
        reference[i]["route"]
        for i in np.linspace(0, len(reference) - 1, a.sample, dtype=int)
    }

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
        o, x, _ = old.fit(bounds)
        v, q, m = extra.fit(bounds)
        p = [j for j, n in m if base <= j < len(b.rhs)]
        hits[np.array(p, dtype=int) - base] += 1
        stats.append({"route": path, "prior": o, "augmented": v, "count": len(p)})
        prices.append(x)
        rebalanced.append(q)
        if len(stats) % 4 == 0:
            print(
                "leaves",
                len(stats),
                len(extra.ids),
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
    floor = min(p["augmented"] for p in stats)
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
        "minimum": floor,
        "new_628": int(sum(p["augmented"] > 628 * bi.UNIT for p in stats)),
    }
    print(report, flush=True)
    a.out.with_suffix(".tree").write_bytes(encode(solved))
    a.out.with_suffix(".info").write_bytes(
        encode({"report": report, "basis": len(ids), "scores": stats})
    )
    np.savez(a.out.with_suffix(".npz"), old=prices, x=rebalanced, hits=hits)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("root", "prefix", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("--sample", type=int, default=64)
    run(cli.parse_args())
