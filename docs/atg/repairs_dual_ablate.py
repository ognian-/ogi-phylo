"""Follow-up controls for temporal pressure, including shuffled temporal exposures."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from bundles_integer import UNIT
from construct_records_bank import decode
from foundry_face import digest, require
from repairs_dual_history import paid_metric, snapshots, temporal
from repairs_dual_leaf import leaves, value
from repairs_dual_refit import run
from turns_branch import load
from turns_dual_rank import pressure
from turns_dual_survivors import menu


def freeze(root, folder):
    t = time.process_time()
    b, _d = load(root / "pass5")
    A, B = menu(json.loads((root / "charged.json").read_text()))
    M = A.toarray().astype(float)
    hist = snapshots(root)
    _, activity = temporal(A, B, hist)
    X = decode((root / "final.points").read_bytes(), b"POINTS2")
    demand = 0.05 + (A @ X[:, :667].T < B[:, None]).mean(axis=1)
    H = paid_metric(root, b)
    x = hist[0][-1]
    diag = np.diag(0.001 + np.clip(x, 0, 1))
    paid = np.linalg.inv(np.linalg.inv(H) - 10)
    r = np.exp(np.clip(B - A @ x, -8, 2))
    seq = np.exp(np.clip(B[:, None] - A @ hist[0].T, -8, 2)).mean(1)
    controls = {
        "identity": (activity, None),
        "diagonal": (activity, diag),
        "paid": (activity, paid),
        "roots": (seq, H),
        "last": (r, H),
        "full": (activity, H),
    }
    for seed in range(10):
        rng = np.random.default_rng(9521 + seed)
        controls[f"permute{seed}"] = (rng.permutation(activity), H)
    orders = {
        key: pressure(M, demand * g, Q, 32).tolist() for key, (g, Q) in controls.items()
    }
    for seed in range(10):
        orders[f"uniform{seed}"] = (
            np.random.default_rng(3114 + seed)
            .choice(len(B), 32, replace=False)
            .tolist()
        )
    require(
        orders["full"]
        == json.loads((folder.parent / "leaf-freeze.json").read_text())["orders"][
            "time_pressure"
        ][:32],
        "repeat",
    )
    spec = {
        "n": len(b.rhs),
        "rows": len(B),
        "orders": orders,
        "cpu": time.process_time() - t,
        "menu": digest(root / "charged.json"),
    }
    save(folder / "leaf-freeze.json", spec)


def check(root, folder):
    """Independently verify every claimed successful leaf using exact arithmetic."""
    spec = json.loads((folder / "leaf-freeze.json").read_text())
    reports = json.loads((folder / "leaf-refit.json").read_text())
    records = json.loads((folder / "leaf-payments.json").read_text())
    n = spec["n"]
    b, _ = load(root / "pass6")
    cost = (np.arange(b.columns) < b.sites).astype(np.int64) * UNIT
    tree = json.loads((root / "last.tree").read_bytes())
    boxes = {
        path: (lo, hi, {int(i) for i in ids if i < n})
        for path, lo, hi, ids, w in leaves(tree, b.columns, 252)
        if max(ids) >= n
    }
    seen = set()
    for trial in reports:
        allowed = {n + i for i in spec["orders"].get(trial["policy"], [])[: trial["k"]]}
        require({v["route"] for v in trial["rows"]} == boxes.keys(), "paths")
        successes = 0
        for row in trial["rows"]:
            path = row["route"]
            if row["n"] <= 627 * UNIT:
                continue
            key = f"{trial['policy']}-{trial['k']}-{path}"
            ids, weights = np.asarray(records[key], np.int64).T
            lo, hi, basic = boxes[path]
            require(
                key not in seen and min(weights) > 0 and set(ids) <= allowed | basic,
                "terms",
            )
            exact = value(b.rows, b.rhs, ids, weights, b.base * UNIT, cost, lo, hi)
            require(exact == row["n"], "verified")
            successes += 1
            seen.add(key)
        require(successes == trial["closed"], "count")
    require(seen == records.keys(), "payment set")
    save(
        folder / "audit.json",
        {"count": len(seen), "sha256": digest(folder / "leaf-payments.json")},
    )
    print("checked", folder.name, len(seen), flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--check-only", action="store_true")
    a = p.parse_args()
    if not a.check_only:
        a.slots = [8, 32]
        a.folder.mkdir(exist_ok=False)
        freeze(a.parent / "branch", a.folder)
        run(a)
    check(a.parent / "branch", a.folder)
