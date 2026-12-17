"""Founder-level costs and paired endpoint comparisons after independent purchase checks."""

import argparse
from itertools import permutations
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_panel_plan import CAP, CASES, METHODS, PREDICT_NS, SEED
from turns_panel_stream import CONTROLS


def summary(method, rows, owners):
    return {
        "method": method,
        "cases": len(rows),
        "trigger": sum(int(x["defer"]) for x in rows),
        "second": sum(len(x["continuation"].split(",")) == 2 for x in rows),
        "owners": sum(bool(x["proof"]) for x in rows),
        "score": sum(int(x["score"]) for x in rows),
        "lower": sum(int(x["lower"]) for x in rows),
        "recovered": sum(
            not int(x["initial_lower"]) and bool(int(x["lower"])) for x in rows
        ),
        "raises": sum(int(x["lower"]) > int(x["initial_lower"]) > 0 for x in rows),
        "gain": sum(
            int(x["lower"]) - int(x["initial_lower"])
            for x in rows
            if int(x["initial_lower"])
        ),
        "vetoes": sum(bool(x["veto"]) for x in rows),
        "retry": sum(int(x["retry"]) for x in rows),
        "refresh": sum(not int(x["defer"]) and int(x["terminal"]) for x in rows),
        "partial": sum(x["stop"].startswith("partial") for x in rows),
        "minimum": sum(x["stop"].startswith("minimum") for x in rows),
        "guard": sum(x["stop"].startswith("guard") for x in rows),
        "peak": max(int(x["used"]) for x in rows),
        "overruns": sum(int(x["used"]) > CAP for x in rows),
        **{
            k: sum(int(r[k]) for r in rows)
            for k in (
                "used",
                "calls",
                "fee",
                "jobs",
                "producer_work",
                "proof_work",
                "verify_work",
                "coordinate",
                "attempts",
                "verified",
            )
        },
        **{k: sum(float(r[k]) for r in rows) for k in ("solve_cpu", "check_cpu")},
        **{
            k: sum(int(r[k]) for r in owners)
            for k in ("upper_saved", "proof_saved", "proof_recovered", "cross_owner")
        },
    }


def contrast(a, b, rows, draw):
    wins = np.array([int(y["score"]) - int(x["score"]) for x, y in rows])
    lo, hi = np.quantile(wins[draw].sum(axis=1), [0.025, 0.975])
    return {
        "method": a,
        "vs": b,
        "gain": int(wins.sum()),
        "wins": int(sum(wins > 0)),
        "ties": int(sum(wins == 0)),
        "losses": int(sum(wins < 0)),
        "lo": float(lo),
        "hi": float(hi),
        "different": sum(x["continuation"] != y["continuation"] for x, y in rows),
        "work_saved": sum(int(y["used"]) - int(x["used"]) for x, y in rows),
        "more_proofs": sum(
            int(bool(x["proof"])) - int(bool(y["proof"])) for x, y in rows
        ),
        "lower_delta_common": sum(
            int(x["lower"]) - int(y["lower"])
            for x, y in rows
            if x["proof"] and y["proof"]
        ),
    }


def rows(root, tag):
    return {(r["case"], r["method"]): r for r in read_rows(root / (tag + ".tsv"))}


def run(d, check):
    root = d / "panel"
    files = [
        root / "live/audit.json",
        root / "control/audit.json",
        root / "ladder/summary.json",
    ]
    for path in files:
        pin(path)
    require(
        read(d / "race/cost.json")["cpu_s"] <= PREDICT_NS / 1e9,
        "prediction exceeded prepaid CPU",
    )
    costs = {}
    live = rows(root / "live", "results")
    control = rows(root / "control", "results")
    require(
        all(
            live[c, "linear"] == dict(control[c, "defer"], method="linear")
            for c in CASES
        ),
        "different linear baseline",
    )
    samples = np.random.default_rng(SEED).integers(
        0, len(CASES), size=(5000, len(CASES))
    )
    for stage, lookup, methods in [
        ("live", live, METHODS),
        ("control", control, CONTROLS),
    ]:
        owners = rows(root / stage, "owners")
        costs[stage + "-totals"] = [
            summary(m, [lookup[c, m] for c in CASES], [owners[c, m] for c in CASES])
            for m in methods
        ]
        costs[stage + "-contrasts"] = [
            contrast(a, b, [(lookup[c, a], lookup[c, b]) for c in CASES], samples)
            for a, b in permutations(methods, 2)
        ]
    labels = [r for r in read_rows(root / "ladder/results.tsv") if int(r["stage"]) == 3]
    eligible = {r["case"] for r in labels}
    require(
        eligible == {c for c in CASES if int(live[c, "linear"]["defer"])},
        "unpaid ladder",
    )
    deferral = []
    for r in labels:
        first = live[r["case"], "linear"]
        require(
            int(r["retained"]) >= int(first["lower"]) and int(r["spent"]) <= CAP,
            "dropped terminal",
        )
        deferral.append(
            {
                "case": r["case"],
                "score": first["score"],
                "before": first["lower"],
                "after": r["retained"],
                "gain": int(r["retained"]) - int(first["lower"]),
                "extra_work": int(r["spent"]) - int(first["used"]),
                "spent": r["spent"],
                "witness": first["witness"],
                "owner": r["owner"],
            }
        )
    costs["graduated"] = deferral
    costs["policies"] = []
    for item in costs["live-totals"]:
        item2 = {
            "method": item["method"],
            "score": item["score"],
            "lower": item["lower"] + sum(r["gain"] for r in deferral),
            "used": item["used"] + sum(r["extra_work"] for r in deferral),
            "peak": max(item["peak"], *(int(r["spent"]) for r in deferral)),
        }
        costs["policies"].append(item2)
    costs["interventions"] = [
        {
            "case": c,
            "method": m,
            **{
                k: control[c, m][k]
                for k in (
                    "score",
                    "lower",
                    "veto",
                    "retry",
                    "terminal",
                    "used",
                    "jobs",
                    "proof_work",
                    "verify_work",
                    "stop",
                    "witness",
                    "proof",
                )
            },
        }
        for c in CASES
        for m in CONTROLS
        if any(
            control[c, j]["veto"]
            or control[c, j]["stop"]
            or control[c, j]["lower"] != control[c, "defer"]["lower"]
            or control[c, j]["score"] != control[c, "defer"]["score"]
            for j in CONTROLS
        )
    ]
    for tag, results in costs.items():
        p = root / (tag + ".tsv")
        table(p, results, check=check or p.exists())
        files.append(p)
        print(tag, len(results), digest(p))
    seal(root / "report.json", [Path(__file__), *files], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
