"""Refit previously paid supports in 32 historical split boxes under locked new menus."""

import json
import time

import numpy as np
from active_parity import add, model, solve
from alternatives_dual import save
from bundles_integer import UNIT
from construct_records_bank import Bank
from foundry_face import digest, require
from preserve_branch import pay
from repairs_dual_leaf import leaves, value
from scipy import sparse
from stitches_dual_basis import cli
from turns_branch import load
from turns_dual_survivors import menu


def run(a):
    t = time.process_time()
    f = a.folder
    spec = json.loads((f / (a.name + ".lock")).read_bytes())
    require(spec["sha"] == digest(f / (a.name + ".json")), "locked")
    A, B = menu(json.loads((f / (a.name + ".json")).read_bytes()))
    root = a.repairs / "branch"
    original, _ = load(root / "cross")
    scores = json.loads((root / "priced.info").read_bytes())["scores"]
    tree = json.loads((root / "priced.tree").read_bytes())
    wanted = {r["route"]: r["augmented"] for r in scores}
    cells = [p for p in leaves(tree, original.columns, 252) if p[0] in wanted]
    require(len(cells) == 32, "historical sample")
    paid = np.unique(np.concatenate([ids for _, _, _, ids, _ in cells]))
    n = len(paid)
    offer = sparse.hstack(
        [
            A,
            sparse.csr_matrix(
                (len(B), original.columns - original.sites), dtype=np.int64
            ),
        ],
        format="csr",
    )
    b = Bank(
        original.sites,
        original.base,
        sparse.vstack([original.rows[paid], offer], format="csr"),
        np.r_[original.rhs[paid], B],
        {},
    )
    del original
    cost = (np.arange(b.columns) < b.sites).astype(np.int64) * UNIT
    roster = {r: n + j for j, r in enumerate(spec["roster"])}
    choices = {
        "baseline": [],
        **{
            f"{k}.{cap}": [roster[v] for v in rows[:cap]]
            for k, rows in spec["orders"].items()
            for cap in (8, 32)
        },
        "union": list(roster.values()),
    }
    h = model(b)
    h.setOptionValue("time_limit", 1500.0)
    add(h, b.rows, b.rhs)
    rows = np.arange(n, len(b.rhs), dtype=np.int32)
    cols = np.arange(b.columns, dtype=np.int32)
    results = {}
    evidence = {"paid": paid.tolist(), "arm": {}, "sha": spec["sha"]}
    collected = {name: [] for name in choices}
    evidence["arm"] = {name: {} for name in choices}
    for path, lo, hi, keys, weights in cells:
        require(
            int(h.changeColsBounds(len(cols), cols, lo.astype(float), hi.astype(float)))
            == 0,
            "cell",
        )
        for rule, selected in choices.items():
            low = np.zeros_like(rows, dtype=float)
            if selected:
                low[np.array(selected) - n] = b.rhs[selected]
            for j, lower in zip(rows, low, strict=True):
                require(
                    int(h.changeRowBounds(int(j), float(lower), 1e30)) == 0,
                    "offer mask",
                )
            score, x, y = solve(h, b)
            require(
                np.min(y) > -1e-6 and np.max(np.r_[b.rhs[:n], low] - b.rows @ x) < 1e-6,
                "residual",
            )
            y[n:][low == 0] = 0
            masses = pay(np.arange(len(y)), y)
            ids, w = np.array(masses, dtype=np.int64).T
            require(set(ids[ids >= n]) <= set(selected), "unauthorized")
            exact = value(b.rows, b.rhs, ids, w, b.base * UNIT, cost, lo, hi)
            require(
                exact / UNIT <= score + 1e-5 and score >= wanted[path] / UNIT - 1e-6,
                "comparison",
            )
            if rule == "baseline":
                require(abs(score - wanted[path] / UNIT) < 1e-5, "previous leaf LP")
            if exact > wanted[path]:
                evidence["arm"][rule][path] = masses
            collected[rule].append(max(0, exact - wanted[path]))
        print(path, time.process_time() - t, flush=True)
    for rule, grades in collected.items():
        gain = np.array(grades) / UNIT
        rec = {
            "changed": int(np.count_nonzero(gain > 1e-6)),
            "sum": float(gain.sum()),
            "mean": float(gain.mean()),
            "maximum": float(gain.max()),
            "cpu": time.process_time() - t,
        }
        print(rule, rec, flush=True)
        results[rule] = dict(rec, gains=grades)
        save(f / "leaf.json", results)
    save(f / "payments.json", evidence)


if __name__ == "__main__":
    run(cli().parse_args())
