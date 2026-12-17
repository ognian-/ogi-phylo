"""Reprice 467 historical branch boxes with and without supported path inequalities."""

from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import encode, require
from construct_records_bank import Bank
from horizons_branch_mask import weights
from horizons_branch_price import matrix
from preserve_branch import ap, bi, pay
from repairs_branch_boxes import leaf_value
from scipy import sparse
from stitches_branch import read
from turns_branch import load


def restore(archive, tree):
    source = archive / "issued"
    parent, _ = load(archive / "more")
    ids = sorted(set(read(archive / "issued.json")["selected"]) | bi.terms(tree))
    require(parent.rows[ids, 667:].max() <= 0, "positive occurrence")
    A = parent.rows[ids, :667]
    B = parent.rhs[ids]
    table = weights(source / "proof.txt")
    keys = [
        {"terms": [[i, 1] for i in k], "rhs": v} for k, v in sorted(set(table.values()))
    ]
    W, rhs = matrix(keys)
    return sparse.vstack([A, W], format="csr"), np.r_[B, rhs]


def boxes(node, path=""):
    if type(node[0]) is not int:
        yield path, []
        return
    j, k, l, r = node
    for direction, subtree in enumerate((l, r)):
        for p, remaining in boxes(subtree, path + "LR"[direction]):
            yield p, [(j, k, direction), *remaining]


def run(a):
    t0 = monotonic()
    tree = read(a.tree)
    rows, rhs = restore(a.archive, tree)
    menus = [(p.stem, *matrix(read(p))) for p in a.menus]
    m = len(rhs)
    allrows = sparse.vstack([rows, *(r for _, r, c in menus)], format="csr")
    costs = np.r_[rhs, *(c for _, r, c in menus)]
    b = Bank(667, 375, allrows, costs, {})
    h = ap.model(b)
    h.setOptionValue("time_limit", 1800.0)
    ap.add(h, allrows, np.r_[rhs, np.full(len(costs) - m, -np.inf)])
    print("restored", m, len(costs) - m, flush=True)
    total = 0
    results = []
    prices = []
    labels = ["restored", *(name for name, _, _ in menus)]

    def switch(offset, count, active):
        index = np.arange(offset, offset + count, dtype=np.int32)
        lower = costs[index].astype(float) if active else np.full(count, -np.inf)
        require(
            all(
                int(h.changeRowBounds(int(i), float(v), np.inf)) == 0
                for i, v in zip(index, lower, strict=True)
            ),
            "row bounds",
        )

    for p, splits in boxes(tree):
        lo = np.zeros(667, np.int64)
        hi = lo + 253
        for j, k, right in splits:
            if right:
                lo[j] = max(lo[j], k + 1)
            else:
                hi[j] = min(hi[j], k)
        require((hi >= lo).all(), "route")
        h.changeColsBounds(
            667, np.arange(667, dtype=np.int32), lo.astype(float), hi.astype(float)
        )
        score, x, y = ap.solve(h, b)
        total += int(h.getInfo().simplex_iteration_count)
        require(
            np.max(abs(y[m:])) < 1e-5 and (rows @ x >= rhs - 1e-5).all(),
            f"unrestored {np.max(abs(y[m:]))} {np.max(rhs - rows @ x)}",
        )
        y[m:] = 0
        cap = leaf_value(b, pay(np.arange(len(y)), y), lo, hi)
        fees = [cap]
        v = [float(score)]
        miss = [0]
        offset = m
        for name, A, B in menus:
            gap = B - A @ x
            hit = int((gap > 1e-6).sum())
            new_score = score
            upper = cap
            if hit:
                switch(offset, len(B), True)
                w, _u, z = ap.solve(h, b)
                total += int(h.getInfo().simplex_iteration_count)
                require(
                    (abs(z[m:offset]) < 1e-5).all()
                    and (abs(z[offset + len(B) :]) < 1e-5).all()
                    and w >= score - 1e-5,
                    "switch",
                )
                z[m:offset] = 0
                z[offset + len(B) :] = 0
                upper = max(upper, leaf_value(b, pay(np.arange(len(z)), z), lo, hi))
                new_score = w
                switch(offset, len(B), False)
            fees.append(int(upper))
            v.append(float(new_score))
            miss.append(hit)
            offset += len(B)
        prices.append(x)
        results.append([p, fees, v, miss])
        if len(results) % 16 == 0:
            a.out.with_suffix(".partial").write_bytes(encode(results))
            print(
                "at",
                len(results),
                "pivots",
                total,
                round(monotonic() - t0, 2),
                flush=True,
            )
    np.savez(
        a.out.with_suffix(".npz"),
        x=prices,
        labels=labels,
        cap=[r[1] for r in results],
        hits=[r[3] for r in results],
    )
    summary = {}
    start = np.array([r[2][0] for r in results])
    for i, name in enumerate(labels):
        cost = np.array([r[2][i] for r in results])
        exact = np.array([r[1][i] for r in results])
        summary[name] = {
            "hit": sum(r[3][i] > 0 for r in results),
            "improved": int(sum(cost - start > 1e-6)),
            "mean": float(np.mean(cost - start)),
            "max": float(np.max(cost - start)),
            "raw_min": float(min(cost)),
            "over628": int(sum(exact > 628 * bi.UNIT)),
            "guarantee": int(min(exact)),
        }
    print(summary, flush=True)
    a.out.with_suffix(".json").write_bytes(
        encode({"summary": summary, "results": results, "pivots": total})
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("archive", "tree", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    run(cli.parse_args())
