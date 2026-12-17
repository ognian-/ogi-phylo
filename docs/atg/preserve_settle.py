"""Reconcile live policies and compare them at one common deadline per founder."""

import argparse
from pathlib import Path
from unittest.mock import patch

import numpy as np
from frontier_actions import read, require, table
import preserve_online as online
from preserve_race_model import ARMS, CASES, SEED
from survive_predict import read_rows


class Simple:
    """Independent fixed and price calendars using just the observed prefix scores."""

    def __init__(self, models, case, bootstrap, cap, method):
        self.depth = {"fixed": 2, "price": 4}[method]
        self.case = case
        self.scores = {}

    def choose(self):
        if len(self.scores) < self.depth:
            return {"action": "open", "arm": ARMS[len(self.scores)], "forecasts": []}
        first, second = (
            ARMS[:2]
            if self.depth == 2
            else sorted(self.scores, key=lambda a: (self.scores[a], a))[:2]
        )
        return {
            "action": "continue",
            "incumbent": first,
            "parent": second,
            "forecasts": [],
        }

    def observe(self, row):
        require(
            row["case"] == self.case and row["arm"] == ARMS[len(self.scores)],
            "wrong prefix",
        )
        self.scores[row["arm"]] = int(row["score"])


def check_run(t, name, check):
    root = t / name
    plan = read(root / "plan.json")
    require(
        plan["cases"] == list(CASES)
        and plan["cap"] == 256
        and plan["mode"] == "complement"
        and plan["method"]
        == (
            name.removeprefix("reserve-") if name.startswith("reserve-") else "residual"
        ),
        "different experiment",
    )
    planner = Simple if plan["method"] in ("fixed", "price") else online.Planner
    with patch.object(online, "Planner", planner):
        online.audit(t, root, check or (root / "summary.json").exists())
    return read_rows(root / "checked.tsv")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    t = args.study.resolve()
    data = {
        n: check_run(t, n, args.check)
        for n in (
            "live",
            "guard",
            "reserve-residual",
            "reserve-linear",
            "reserve-fixed",
            "reserve-price",
            "reserve-shuffle",
        )
    }
    summaries = [{"rule": k, **read(t / k / "summary.json")} for k in data]
    table(t / "release/live.tsv", summaries, check=args.check)
    resample = np.random.default_rng(SEED).integers(
        0, len(CASES), size=(5000, len(CASES))
    )
    results = []
    for action, other in (
        ("guard", "live"),
        ("reserve-residual", "guard"),
        *(
            ("reserve-residual", x)
            for x in data
            if x not in ("guard", "reserve-residual")
        ),
    ):
        a, b = data[action], data[other]
        delta = np.array(
            [int(y["score"]) - int(x["score"]) for x, y in zip(a, b, strict=True)]
        )
        lo, hi = np.quantile(delta[resample].sum(axis=1), [0.025, 0.975])
        gains = [
            int(x["lower"]) - int(y["lower"])
            for x, y in zip(a, b, strict=True)
            if int(x["lower"]) and int(y["lower"])
        ]
        results.append(
            {
                "rule": action,
                "against": other,
                "saving": int(delta.sum()),
                "wins": int(sum(delta > 0)),
                "losses": int(sum(delta < 0)),
                "p025": float(lo),
                "p975": float(hi),
                "paired_proofs": len(gains),
                "paired_proof_gain": sum(gains),
                "proof_wins": sum(v > 0 for v in gains),
                "proof_losses": sum(v < 0 for v in gains),
            }
        )
    table(t / "release/live-paired.tsv", results, check=args.check)


if __name__ == "__main__":
    main()
