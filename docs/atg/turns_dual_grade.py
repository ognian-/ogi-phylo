"""Warm nested quota refits with independent resets between menu-ranking rules."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity import add, model, solve
from alternatives_dual import save
from bundles_integer import assess
from foundry_face import digest, require
from preserve_branch import pay
from turns_branch import load
from turns_dual_rank import POLICIES


def restore(b, h, A, n, ids, selected):
    """Retain all prior hard rows and the selected menu prefix and no other offers."""
    chosen = set(selected)
    require(
        set(ids[ids >= n]) == chosen and len(set(ids)) == len(ids),
        "selection integrity",
    )
    pivots = 0
    for step in range(160):
        value, x, y = solve(h, b)
        pivots += h.getInfo().simplex_iteration_count
        error = b.rhs[:n] - A @ x
        misses = np.flatnonzero(error > 1e-6)
        if not len(misses):
            require(
                np.min(y) >= -1e-6
                and np.min(x) >= -1e-6
                and np.max(b.rhs[selected] - b.rows[selected] @ x) <= 1e-6,
                "menu fit",
            )
            load = b.rows[ids].T @ y
            require(
                np.max(load - (np.arange(b.columns) < b.sites)) <= 1e-6
                and abs(value - b.base - b.rhs[ids] @ y) < 1e-5,
                "dual feasibility",
            )
            paid = pay(ids, y)
            exact = assess(b, int(value - 1e-5), paid)[0]
            require({i for i, v in paid if i >= n} <= chosen, "foreign weight")
            return (
                ids,
                {
                    "v": float(value),
                    "pivots": int(pivots),
                    "passes": step + 1,
                    "terms": len(paid),
                    "priced": sum(i >= n for i, v in paid),
                    "exact": exact,
                },
                paid,
            )
        batch = misses[np.argsort(-error[misses], kind="stable")[:256]]
        require(not len(np.intersect1d(ids, batch)), "working precision")
        add(h, A[batch], b.rhs[batch])
        ids = np.r_[ids, batch]
    raise RuntimeError("full refit did not converge")


def grade(f, tag, b, base, policies=POLICIES):
    start = time.process_time()
    frozen = f / (tag + "-freeze.json")
    spec = json.loads(frozen.read_text())
    require(spec["source"] == digest(f / (tag + "-base.npz")), "freeze drift")
    n = spec["n"]
    A = b.rows[:n].astype(float)
    require(np.max(b.rhs[:n] - A @ base["x"]) <= 1e-6, "base state")
    summary = {"label": tag, "initial": spec["v"], "freeze": digest(frozen), "rows": []}
    paid = {}
    for panel in spec["panels"]:
        fold = panel["fold"]
        for policy in policies:
            ids = base["active"].copy()
            h = model(b)
            add(h, A[ids], b.rhs[ids])
            ranking = np.array(panel["choices"][policy], dtype=np.int64)
            require(
                np.all(base["folds"][ranking] == fold)
                and np.all(base["gap"][ranking] > 1e-6),
                "out of fold",
            )
            prev = 0
            current = spec["v"]
            began = time.process_time()
            for k in spec["slots"]:
                s = time.process_time()
                selected = n + ranking[:k]
                add(h, b.rows[selected[prev:]], b.rhs[selected[prev:]])
                ids = np.r_[ids, selected[prev:]]
                ids, stats, dollars = restore(b, h, A, n, ids, selected)
                require(stats["v"] >= current - 1e-5, "nested objective")
                current = stats["v"]
                stats.update(
                    fold=fold,
                    policy=policy,
                    k=k,
                    cpu=time.process_time() - s,
                    elapsed=time.process_time() - began,
                )
                paid[f"{fold}-{policy}-{k}"] = dollars
                prev = k
                summary["rows"].append(stats)
            summary["cpu"] = time.process_time() - start
            save(f / (tag + "-grade.json"), summary)
            save(f / (tag + "-payments.json"), paid)
            print(
                tag,
                fold,
                policy,
                [round(v["v"], 7) for v in summary["rows"][-len(spec["slots"]) :]],
                round(summary["cpu"], 2),
                flush=True,
            )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--labels", nargs="+", default=["search", "deeper"])
    a = p.parse_args()
    for label in a.labels:
        b, _ = load(a.parent / "growth" / label)
        grade(a.folder, label, b, np.load(a.folder / (label + "-base.npz")))
