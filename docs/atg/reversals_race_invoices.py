"""Reconcile choice-specific solve, proof and replay costs with the external paid branch audit."""

from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from frontier_actions import require
from reversals_race_geometry import SEED
from reversals_race_grade import interval, run
from reversals_race_history import SIZES
from stitches_rights import owner

FIELDS = (
    "generator",
    "scanner",
    "menu",
    "producer",
    "proof_work",
    "verify",
    "other",
    "reserve",
)
VALUES = ("score", "floor", "jobs", "full", "retained", "total")
CPU = ("paid_cpu", "replay_cpu")


def totals(a, b, d):
    def array(key, rows):
        return np.array([int(r[key]) for r in rows])

    rows = {key: array(key, a).sum().item() for key in (*FIELDS, *VALUES)}
    for k in CPU:
        rows[k] = sum(float(r[k]) for r in a)
    for k, sign in (("score", 1), ("floor", -1), ("total", 1)):
        delta = sign * (array(k, b) - array(k, a))
        low, high = interval(delta, d)
        rows.update(
            {
                k + "_saving": int(delta.sum()),
                k + "_lo": low,
                k + "_hi": high,
                k + "_gross": int(np.maximum(0, delta).sum()),
                k + "_loss": int(-np.minimum(0, delta).sum()),
            }
        )
    return rows


def invoices(r):
    panel = r / "panel"
    verify_pins(panel / "audit.json")
    data = {(*owner(p), p["policy"]): p for p in read_rows(panel / "accounts.tsv")}
    for row in data.values():
        require(sum(int(row[k]) for k in FIELDS) == int(row["total"]), "tariff")
        require(
            Path(row["proof"]).is_file() and Path(row["witness"]).is_file(), "owners"
        )
    result = []
    root = r / "race"
    detail = read_rows(root / "selected.tsv") + read_rows(root / "control_choices.tsv")
    for group, n in SIZES.items():
        draw = np.random.default_rng(SEED).integers(n, size=(5000, n))
        for method in sorted({p["method"] for p in detail}):
            selected = [
                p for p in detail if p["group"] == group and p["method"] == method
            ]
            actions = [data[*owner(p), p["route"]] for p in selected]
            single = [data[*owner(p), "tbr24"] for p in selected]
            require(len(actions) == n, "cohort coverage")
            for p, q in zip(selected, actions, strict=True):
                require(
                    p["price"] == q["score"]
                    and all(
                        p[k] == q[k] for k in ("total", "jobs", "floor", "retained")
                    ),
                    "meter drift",
                )
            result.append(
                {"group": group, "method": method, **totals(actions, single, draw)}
            )
    return {"invoices": result}


if __name__ == "__main__":
    run(invoices)
