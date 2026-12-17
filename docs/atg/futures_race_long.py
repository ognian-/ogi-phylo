"""Exploratory use of extra TBR jobs on nonbuyers, keeping every registered choice fixed."""

from pathlib import Path

from frontier_actions import digest, require
from futures_race_grade import (
    CAP,
    FEE,
    GROUPS,
    comparison,
    endpoint,
    key_indices,
    locked,
    market,
    run,
)
from futures_race_model import METHODS, STAGES
from futures_race_profile import owner
from reach_panel_runs import pin
from survive_predict import read_rows


def extension(w, trials):
    paths = w / "rights/extended"
    pin(paths / "grade.json")
    terminal = {owner(r): r for r in read_rows(paths / "contrasts.tsv")}
    purchases = {owner(r): r for r in read_rows(paths / "runs.tsv")}
    require(
        len(terminal) == 80 and purchases.keys() == terminal.keys(), "missing TBR24"
    )
    for i, r in terminal.items():
        p = purchases[i]
        start = trials[i, "tbr12"]
        require(
            r["mode"] == p["mode"] == "tbr24"
            and start["spent"] == p["spent"]
            and start["remaining"] == p["remaining"]
            and start["admission"] == r["admission"]
            and int(p["work"]) + int(p["spent"])
            == int(p["total"])
            == int(r["total"])
            <= CAP - 4_000_000
            and int(p["jobs"]) <= 24
            and int(p["job24"]) == int(p["price"]) == int(r["price"])
            and int(r["floor"])
            == max(
                int(start["opening_floor"]),
                int(start["predecessor_floor"]),
                int(p["lower"] or 0),
            )
            and digest(Path(p["folder"]) / "check.stdout") == p["receipt"],
            ("24-job counterfactual", i),
        )
        trials[i, "tbr24"] = r


def longer(w):
    forecasts, buy = locked(w)
    trials, fees = market(w)
    extension(w, trials)
    results = []
    detail = []
    for group in GROUPS:
        keys = key_indices(group)
        for stage in STAGES:
            for ref in ("tbr8", "tbr10", "tbr12", "tbr24"):
                a = {k: endpoint(trials, fees, k, stage, "race") for k in keys}
                b = {k: endpoint(trials, fees, k, stage, ref) for k in keys}
                direct = sum(int(trials[k, ref]["total"]) for k in keys)
                for method in (*METHODS, "direct-survival"):
                    if method == "direct-survival":
                        order = sorted(
                            keys,
                            key=lambda k: (-forecasts[k, stage]["direct_survive"], k),
                        )
                        selected = set(order[: len(order) // 4])
                    else:
                        selected = {k for k in keys if buy[k, stage, method]}
                    prices = [a[k] if k in selected else b[k] for k in keys]
                    work = sum(r["work"] for r in prices)
                    require(
                        work
                        == FEE * len(keys)
                        + sum(
                            int(trials[k, "race" if k in selected else ref]["total"])
                            + (fees[k] if k not in selected and stage == "menu" else 0)
                            for k in keys
                        ),
                        "unpaid refusal",
                    )
                    common = {
                        "group": group,
                        "stage": stage,
                        "control": ref,
                        "method": method,
                    }
                    results.append(
                        {
                            **common,
                            "bought": len(selected),
                            **{
                                k: sum(r[k] for r in prices)
                                for k in ("score", "lower", "jobs", "complete", "work")
                            },
                            "all_tbr_work": direct,
                            "premium_vs_raw": work - direct,
                            "max": max(r["work"] for r in prices),
                            **comparison(prices, [b[k] for k in keys]),
                        }
                    )
                    for row in prices:
                        i = owner(row)
                        if i in selected:
                            detail.append(
                                {
                                    **common,
                                    "case": row["case"],
                                    "gain": b[i]["score"] - row["score"],
                                    "lb": row["lower"] - b[i]["lower"],
                                    "delta": row["work"] - b[i]["work"],
                                    "completed_race": row["complete"],
                                    "completed_control": b[i]["complete"],
                                }
                            )
    return {"long": results, "chosen": detail}


if __name__ == "__main__":
    run(longer)
