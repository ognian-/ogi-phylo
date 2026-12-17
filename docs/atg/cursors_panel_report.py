"""Price the live policies, paid controls, and paired whole-founder contrasts."""

import argparse
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from cursors_panel_plan import CASES, LIVE_CAP, METHODS, SEED
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def contrast(method, baseline, deltas, draws):
    delta = np.asarray(deltas)
    lo, hi = np.quantile(delta[draws].sum(1), [0.025, 0.975])
    return {
        "method": method,
        "against": baseline,
        "gain": int(delta.sum()),
        "wins": int(sum(delta > 0)),
        "ties": int(sum(delta == 0)),
        "losses": int(sum(delta < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def run(w, check):
    root = w / "panel/live"
    alt = w / "panel/ablation"
    files = [root / "owners.json", alt / "summary.json", w / "panel/grade.json"]
    for path in files:
        pin(path)

    def lookup(folder, name, cap=None):
        rows = read_rows(folder / (name + ".tsv"))
        return {
            (r["case"], r["method"]): r for r in rows if not cap or r["cap"] == str(cap)
        }

    policies = lookup(root, "results")
    labels = lookup(root, "owners")
    static = lookup(w / "panel", "schedules", 256)
    ordinary = {r["case"]: r for r in read_rows(alt / "control.tsv")}
    totals = []
    contrasts = []
    draws = np.random.default_rng(SEED).integers(0, len(CASES), size=(5000, len(CASES)))
    for m in METHODS:
        rows = [policies[c, m] for c in CASES]
        owners = [labels[c, m] for c in CASES]
        reserve = [static[c, m] for c in CASES]
        require(
            {r["case"] for r in rows if int(r["defer"])} == set(ordinary),
            "trigger set drift",
        )
        live = np.array([int(r["score"]) for r in rows])
        for key in (
            "single",
            "price",
            "price-rank",
            "linear",
            "incidence",
            "shrunk",
            "full",
            "shuffle",
            "paired",
            "leader",
        ):
            contrasts.append(
                contrast(
                    m,
                    key,
                    [int(policies[c, key]["score"]) for c in CASES] - live,
                    draws,
                )
            )
        for key in ("score256", "hard256", "planned256"):
            contrasts.append(
                contrast(m, key, [int(r[key]) for r in reserve] - live, draws)
            )
        reserve_nondefer = [
            int(ordinary[r["case"]]["score"])
            if r["case"] in ordinary
            else int(r["score"])
            for r in rows
        ]
        contrasts.append(
            contrast(m, "no-trigger", [s for s in reserve_nondefer] - live, draws)
        )
        totals.append(
            {
                "method": m,
                "buyers": sum(len(r["continuation"].split(",")) == 2 for r in rows),
                "deferrals": sum(int(r["defer"]) for r in rows),
                "score": int(sum(live)),
                "single_best": sum(
                    int(r["score"])
                    == min(int(policies[r["case"], m]["score"]) for m in METHODS)
                    for r in rows
                ),
                "proofs": sum(bool(r["proof"]) for r in rows),
                "lower_sum": sum(int(r["lower"]) for r in rows),
                "renewed": sum(
                    bool(r["proof"]) and not int(r["initial_lower"]) for r in rows
                ),
                "improvements": sum(
                    int(r["lower"]) > int(r["initial_lower"]) > 0 for r in rows
                ),
                "lb_gain": sum(
                    int(r["lower"]) - int(r["initial_lower"])
                    for r in rows
                    if int(r["initial_lower"])
                ),
                "suppressed": sum(r["stop"].startswith("guard") for r in rows),
                "partial": sum(r["stop"].startswith("partial") for r in rows),
                "missed_start": sum(r["stop"].endswith("step0") for r in rows),
                "max_paid": max(int(r["used"]) for r in rows),
                "overruns": sum(int(r["used"]) > LIVE_CAP for r in rows),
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
                **{
                    k: sum(float(r[k]) for r in rows)
                    for k in ("solve_cpu", "check_cpu")
                },
                **{
                    k: sum(int(r[k]) for r in owners)
                    for k in (
                        "upper_saved",
                        "proof_saved",
                        "proof_recovered",
                        "cross_owner",
                    )
                },
                "planned": sum(int(r["planned256"]) for r in reserve),
                "reserve": sum(int(r["score256"]) for r in reserve),
                "reserve_over": sum(bool(int(r["overrun256"])) for r in reserve),
                "reserve_owned": sum(bool(r["score256_lower"]) for r in reserve),
                "no_trigger": sum(reserve_nondefer),
            }
        )
    control = []
    for c, ab in ordinary.items():
        new = policies[c, "linear"]
        old = static[c, "linear"]
        control.append(
            {
                **ab,
                "reserve": old["score256"],
                "reserve_lower": old["score256_lower"],
                "reserve_paid": old["used256"],
                "defer_score": new["score"],
                "defer_lower": new["lower"],
                "defer_used": new["used"],
                "defer_jobs": new["jobs"],
                "defer_proof": new["proof"],
                "defer_witness": new["witness"],
            }
        )
    for name, rows in (
        ("totals", totals),
        ("contrasts", contrasts),
        ("control", control),
    ):
        path = root / (name + ".tsv")
        table(path, rows, check=check or path.exists())
        files.append(path)
        print(name, len(rows), digest(path))
    seal(root / "report.json", [*files, Path(__file__)], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
