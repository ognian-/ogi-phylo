"""Reprice the frozen admissions in every affected branch box with prior positive rows."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity import add, model, solve
from alternatives_dual import save
from bundles_integer import UNIT
from foundry_face import digest, require
from preserve_branch import pay
from repairs_dual_leaf import leaves, value
from turns_branch import load


def run(a):
    t = time.process_time()
    root = a.parent / "branch"
    f = a.folder
    spec = json.loads((f / "leaf-freeze.json").read_text())
    b, _d = load(root / "pass6")
    n = spec["n"]
    require(spec["menu"] == digest(root / "charged.json"), "menu")
    tree = json.loads((root / "last.tree").read_bytes())
    cells = [r for r in leaves(tree, b.columns, 252) if max(r[3]) >= n]
    require(len(cells) == 144, "affected boxes")
    order = np.arange(b.columns, dtype=np.int32)
    cost = (order < b.sites).astype(np.int64) * UNIT
    threshold = 627 * UNIT
    reports = []
    evidence = {}
    for name in ["no-new", *spec["orders"]]:
        controls = spec["orders"].get(name, [])
        slots = [0] if not controls else a.slots
        results = {k: [] for k in slots}
        for path, lo, hi, ids, w in cells:
            old = ids[ids < n]
            rows = old.copy()
            h = model(b)
            require(
                int(
                    h.changeColsBounds(
                        len(order), order, lo.astype(float), hi.astype(float)
                    )
                )
                == 0,
                "bounds",
            )
            add(h, b.rows[old], b.rhs[old])
            added = 0
            for k in slots:
                take = np.array(controls[added:k], np.int64) + n
                if len(take):
                    add(h, b.rows[take], b.rhs[take])
                rows = np.r_[rows, take]
                added = k
                score, x, y = solve(h, b)
                require(
                    np.min(y) > -1e-6
                    and np.max(b.rhs[rows] - b.rows[rows] @ x) <= 1e-6
                    and np.all(x >= lo - 1e-6)
                    and np.all(x <= hi + 1e-6),
                    "restricted primal",
                )
                weights = pay(rows, y)
                keys, masses = np.array(weights, dtype=np.int64).T
                exact = value(b.rows, b.rhs, keys, masses, b.base * UNIT, cost, lo, hi)
                require(exact / UNIT <= score + 1e-5, "dual feasibility")
                # Keep the stronger of refitted and masked historical payments.
                mask = (ids < n) | np.isin(ids, rows)
                fallback = value(
                    b.rows, b.rhs, ids[mask], w[mask], b.base * UNIT, cost, lo, hi
                )
                if fallback > exact:
                    weights = np.column_stack([ids[mask], w[mask]]).tolist()
                    exact = fallback
                result = {
                    "route": path,
                    "n": int(exact),
                    "float": float(score),
                    "paid": sum(i >= n for i, m in weights),
                }
                results[k].append(result)
                if exact > threshold:
                    evidence[f"{name}-{k}-{path}"] = weights
        for k, vals in results.items():
            closed = sum(v["n"] > threshold for v in vals)
            record = {
                "policy": name,
                "k": k,
                "closed": closed,
                "shortfall": sum(max(0, threshold + 1 - v["n"]) for v in vals) / UNIT,
                "min": min(v["n"] for v in vals) / UNIT,
                "cpu": time.process_time() - t,
            }
            print(record, flush=True)
            reports.append(dict(record, rows=vals))
        save(f / "leaf-refit.json", reports)
    save(f / "leaf-payments.json", evidence)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--slots", type=int, nargs="+", default=[8, 32, 128])
    run(p.parse_args())
