"""Audit packed dual costs and all charged cycle ranks independently of the discovery kernel."""

import argparse
import json
from pathlib import Path

import numpy as np
from alternatives_dual import save
from bundles_integer import assess
from cursors_dual_residual import load
from foundry_face import require
from preserve_branch import pay


def cycle_rank(raw, left, right):
    group = {}
    parent = []

    def label(side, key):
        key = side, key
        if key not in group:
            group[key] = len(parent)
            parent.append(len(parent))
        return group[key]

    def pick(i):
        while parent[i] != i:
            i = parent[i]
        return i

    edges = set()
    for a, b in zip(raw[left].T, raw[right].T, strict=True):
        edges.add((label(0, a.tobytes()), label(1, b.tobytes())))
    total = 0
    for i, j in sorted(edges):
        i, j = pick(i), pick(j)
        if i == j:
            total += 1
        else:
            parent[j] = i
    return total


def verify_row(b, index, recipe, raw, prior):
    i, j, r, l, h, u, w = recipe
    require(
        0 <= i < prior
        and 0 <= j < prior
        and i != j
        and b.rhs[i] == l
        and b.rhs[j] == h
        and b.rhs[index] == l + h + r,
        "source costs",
    )
    for k, support in ((i, u), (j, w)):
        row = b.rows[k]
        require(
            support == row.indices.tolist()
            and (row.data == 1).all()
            and 2 <= len(support) <= 32
            and max(support) < len(raw),
            "component support",
        )
    rank = cycle_rank(raw, u, w)
    require(
        0 < r == rank and not (b.rows[index] - b.rows[i] - b.rows[j]).nnz,
        "cycle mismatch",
    )
    return bool(set(u).intersection(w))


def check(f, label):
    d = np.load(f / "base.npz")
    b, extra, fit = load(f, label)
    n = json.loads((f / "joined.info").read_text())["prior"]
    recipes = json.loads((f.parent / "branch/rows-proof.json").read_text()) + extra
    require(n + len(recipes) == len(b.rhs), "row count")
    payment = pay(fit["active"], fit["y"])
    exact = assess(b, 625, payment)
    rows = [i for i, m in payment if i >= n]
    overlap = sum(verify_row(b, i, recipes[i - n], d["raw"], n) for i in rows)
    stats = {"label": label, "exact": exact, "cycles": len(rows), "overlap": overlap}
    print(stats, flush=True)
    save(f / (label + ".checked"), stats)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("label")
    a = p.parse_args()
    check(a.folder, a.label)
