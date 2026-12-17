"""Restrict a real checked split-tree dual to frozen nominations at the same leaf boxes."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from bundles_integer import UNIT
from construct_records_bank import decode
from foundry_face import digest, require
from repairs_dual_history import paid_metric, rankings, snapshots
from turns_branch import load
from turns_dual_survivors import menu


def freeze(root, folder):
    start = time.process_time()
    b, _d = load(root / "pass5")
    rows = json.loads((root / "charged.json").read_bytes())
    X = decode((root / "final.points").read_bytes(), b"POINTS2")
    require(np.max(b.rhs[:, None] - b.rows @ X.T) <= 0, "parents")
    A, B = menu(rows)
    gap = B[:, None] - A @ X[:, :667].T
    require(len(B) == 884 and (gap.max(0) > 0).all(), "challenge")
    t = snapshots(root)
    require(np.max(B - A @ t[0][-1]) < 1e-6, "positive-price controls")
    rank = rankings(A, B, t, gap > 0, 128, paid_metric(root, b))
    # All pass6 data and proof labels are unavailable until after this file is written.
    info = {
        "n": len(b.rhs),
        "rows": len(rows),
        "orders": {k: v.tolist() for k, v in rank.items()},
        "cpu": time.process_time() - start,
        "menu": digest(root / "charged.json"),
    }
    save(folder / "leaf-freeze.json", info)
    print("freeze", info["cpu"], flush=True)


def leaves(tree, columns, cap):
    stack = [("", tree, np.zeros(columns, np.int64), np.full(columns, cap, np.int64))]
    while stack:
        path, t, lo, hi = stack.pop()
        if type(t[0]) is int:
            j, k, left, right = t
            require(0 <= j < columns and lo[j] <= k < hi[j], "box extent")
            lower, upper = lo.copy(), hi.copy()
            lower[j] = k + 1
            upper[j] = k
            stack.append((path + "R", right, lower, hi))
            stack.append((path + "L", left, lo, upper))
        else:
            ids, weights = np.asarray(t, dtype=np.int64).T
            require(len(ids) == len(set(ids)) and min(weights) > 0, "leaf terms")
            yield path, lo, hi, ids, weights


def value(A, B, ids, weights, base, cost, lo, hi):
    if not len(ids):
        return base + int(np.minimum(cost * lo, cost * hi).sum())
    # Check a conservative upper bound on the weighted integer accumulation.
    subset = A[ids]
    total = sum(map(int, weights))
    width = max(map(int, np.diff(subset.indptr)))
    top = max(abs(int(subset.data.min())), abs(int(subset.data.max())))
    require(
        (total * width * top + int(cost.sum())) * int(max(hi)) < 2**63
        and total * int(np.max(np.abs(B[ids]))) < 2**63,
        "integer range",
    )
    slack = cost - subset.T @ weights
    return base + int(B[ids] @ weights) + int(np.minimum(slack * lo, slack * hi).sum())


def grade(root, folder):
    start = time.process_time()
    spec = json.loads((folder / "leaf-freeze.json").read_text())
    require(spec["menu"] == digest(root / "charged.json"), "menu digest")
    b, d = load(root / "pass6")
    n = spec["n"]
    A, B = menu(json.loads((root / "charged.json").read_bytes()))
    require(
        np.array_equal(B, b.rhs[n:])
        and not (b.rows[n:, :667] - A).nnz
        and b.rows[n:, 667:].nnz == 0,
        "appended menu",
    )
    X = decode((root / "final.points").read_bytes(), b"POINTS2")
    gaps = B[:, None] - A @ X[:, :667].T
    active = d["active"][d["y"] > 1e-9]
    require(not (active >= n).any(), "paid root")
    tree = json.loads((root / "last.tree").read_bytes())
    certificate = {
        r["route"]: r["n"] for r in json.loads((root / "last.leaves").read_bytes())
    }
    cells = list(leaves(tree, b.columns, 252))
    goal = 627 * UNIT
    cost = (np.arange(b.columns) < b.sites).astype(np.int64) * UNIT
    frozen = []
    for path, lo, hi, ids, weights in cells:
        require(min(ids) >= 0 and max(ids) < len(b.rhs), "row extent")
        exact = value(b.rows, b.rhs, ids, weights, b.base * UNIT, cost, lo, hi)
        require(exact == certificate[path] and exact > goal, "leaf identity")
        if not (ids >= n).any():
            continue
        # The old part is fixed; only weights on the new triples can disappear.
        old = ids[ids < n]
        pay = weights[ids < n]
        base = b.base * UNIT + int(b.rhs[old] @ pay)
        slack = cost - b.rows[old].T @ pay
        fresh = ids[ids >= n] - n
        weights = weights[ids >= n]
        frozen.append((path, base, slack, lo, hi, fresh, weights))
    used = sorted({int(j) for *_, ids, wt in frozen for j in ids})
    info = {"used": used, "leaves": len(cells), "affected": len(frozen), "rows": []}

    def assess(policy, order):
        chosen = np.zeros(len(B), bool)
        chosen[order] = True
        bounds = []
        for path, base, slack, lo, hi, fresh, weights in frozen:
            take = chosen[fresh]
            z = fresh[take] + n
            score = value(b.rows, b.rhs, z, weights[take], base, slack, lo, hi)
            bounds.append(score)
        missed = sum(v <= goal for v in bounds)
        outcome = {
            "policy": policy,
            "k": len(order),
            "parents": int(np.sum(gaps[order].max(axis=0, initial=0) > 0)),
            "paid": int(sum(chosen[used])),
            "retained": len(frozen) - missed,
            "open": missed,
            "threshold": sum(max(0, goal + 1 - v) for v in bounds) / UNIT,
            "min": min(bounds) / UNIT,
        }
        info["rows"].append(outcome)
        print(outcome, flush=True)

    assess("drop", [])
    for tag, order in spec["orders"].items():
        for k in (8, 32, 128):
            assess(tag, order[:k])
    assess("all", used)
    info["cpu"] = time.process_time() - start
    save(folder / "leaf-grade.json", info)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    a = p.parse_args()
    freeze(a.parent / "branch", a.folder)
    grade(a.parent / "branch", a.folder)
