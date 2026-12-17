"""Replay a predeclared NNI veto at the first voluntary half-point stop."""

import argparse
from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

import horizons_panel_start as cohort
import numpy as np
from alternatives_rights import verify_pins
from frontier_actions import digest, require
from futures_hold_grade import path
from futures_tail_paths import packed, snapshot
from horizons_guard_open import SEED
from horizons_value_fit import history
from stitches_rights import collection, fee, save


def physical(m):
    return (
        m.order,
        m.total,
        m.prices,
        m.witness,
        m.source,
        m.probes,
        tuple(digest(p) if p else None for p in m.paths),
    )


def veto(m, case, multi):
    require(m.complete(), "incomplete stop")
    with patch.object(cohort, "SEED", SEED):
        cost = packed(cohort.inputs(case, multi))
    projected = []
    for p, price in zip(m.paths, m.prices, strict=True):
        tree, _, literal = snapshot(p)
        route = path(tree, cost)
        require(literal == price == route[0], "physical position")
        projected.append(route[-1])
    return min(projected) < m.total, min(projected)


def grade(study, check):
    root = study / "guard"
    verify_pins(root / "bills.json")
    half, review, tbr = (collection(root, k) for k in ("half", "review", "tbr24"))
    require(len(half) == 80 and half.keys() == review.keys() == tbr.keys(), "cohort")
    decisions, effects, timing = [], [], []
    for k in sorted(half):
        g, c = k
        h, r = half[k], review[k]
        order = h["order"]
        stop = int(h["stopped"])
        require(r["order"].startswith(order) and int(r["stopped"]) == 0, "route")
        begin = process_time_ns()
        marks = history(root / "live/half" / g / c, order)
        require(len(marks) == len(order), "prefix")
        m = marks[-1]
        overrule, best = veto(m, c, g == "multi") if stop else (False, None)
        work = fee(process_time_ns() - begin)
        physical_review = history(root / "live/review" / g / c, order)
        require(
            list(map(physical, marks)) == list(map(physical, physical_review)),
            f"common state {k}",
        )
        if not stop:
            require(
                order == r["order"]
                and h["price"] == r["price"]
                and h["floor"] == r["floor"],
                f"diverged without stop {k}",
            )
        key = {"group": g, "case": c}
        timing.append({**key, "fee": work})
        decisions.append(
            {
                **key,
                "order": order,
                "chart": m.total,
                "stop": stop,
                "best": best,
                "veto": int(overrule),
                "cost_of_stop": int(h["price"]) - int(r["price"]),
                "proof_loss": int(r["floor"]) - int(h["floor"]),
            }
        )
        for method, route in [
            ("half", h),
            ("guard", r if overrule else h),
            ("tbr24", tbr[k]),
            ("review", r),
        ]:
            require(
                route["alignment"] == r["alignment"]
                and route["reference"] == r["reference"]
                and int(route["total"]) <= 56_000_000,
                "same observations and cap",
            )
            effects.append(
                {
                    **key,
                    "method": method,
                    "route": route["method"],
                    "price": int(route["price"]),
                    "floor": int(route["floor"]),
                    "work": int(route["total"]),
                    "saving": int(r["price"]) - int(route["price"]),
                    "proof": int(route["floor"]) - int(r["floor"]),
                    "saved_work": int(r["total"]) - int(route["total"]),
                }
            )

    if not check and not (root / "timing.tsv").exists():
        save(root / "timing.tsv", timing, False)
    timed = collection(root, "timing")
    require(timed.keys() == half.keys(), "timing coverage")
    maximum = max(int(t["fee"]) for t in timed.values())
    print("Maximum veto CPU fee", maximum)
    require(maximum <= 4_000_000, "planning overrun")
    save(root / "decisions.tsv", decisions, check)
    save(root / "effects.tsv", effects, check)
    totals = []
    for g, n in [("base", 64), ("multi", 16)]:
        rng = np.random.default_rng(SEED)
        indices = rng.integers(0, n, size=(5000, n))
        decisions_g = [d for d in decisions if d["group"] == g]
        for name in ("review", "half", "guard", "tbr24"):
            rows = [e for e in effects if e["group"] == g and e["method"] == name]
            require(len(rows) == n, "population")
            summary = {"group": g, "method": name, "n": n}
            for field in ("price", "floor", "work", "saving", "proof", "saved_work"):
                x = np.array([r[field] for r in rows])
                summary[field] = int(x.sum())
                if field in ("saving", "proof", "saved_work"):
                    bounds = np.quantile(x[indices].sum(axis=1), [0.025, 0.975])
                    summary[field + "_bounds"] = ",".join(f"{z:g}" for z in bounds)
            summary["wins"] = sum(e["saving"] > 0 for e in rows)
            summary["losses"] = sum(e["saving"] < 0 for e in rows)
            summary["stops"] = (
                sum(d["stop"] for d in decisions_g) if name in ("half", "guard") else 0
            )
            summary["vetoes"] = (
                sum(d["veto"] for d in decisions_g) if name == "guard" else 0
            )
            totals.append(summary)
    save(root / "totals.tsv", totals, check)
    print((root / "totals.tsv").read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.study.resolve(), args.check)
