"""Separate local survival, winning the continuation and beating the long control."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows
from frontier_actions import require
from futures_race_metrics import auc
from futures_tail_fit import MODES, probe
from stitches_rights import collection, owner, save


def run(study, check):
    root = study / "hold"
    choices = collection(root, "choices")
    estimates = collection(root / "race", "decisions")
    bills = {(*owner(r), r["policy"]): r for r in read_rows(root / "live.tsv")}
    detail = []
    for key, c in choices.items():
        a, b, control = [bills[*key, k] for k in (*MODES, "tbr24")]
        pair = probe(a["folder"])
        k = a["cursors"].index("l")
        forecasts = estimates[key]
        active = int(c["price"])
        require(active == int(pair[0][0] > pair[1][0]), "price disagreement")
        prices = [int(r["price"]) for r in (a, b)]
        direct = int(control["price"])
        item = {
            "group": key[0],
            "case": key[1],
            "label_position": k,
            "survives": int(active == k),
            "profit": direct - prices[active],
            "label_advantage": prices[1 - k] - prices[k],
            "label_vs_long": direct - prices[k],
            "local_advantage": pair[1 - k][0] - pair[k][0],
            "opportunity": prices[active] - min(prices),
            "gate": int(forecasts["buy_direct_survive"]),
            "score": float(forecasts["direct_survive"]),
        }
        for name in ("forecast", "local", "greedy4"):
            chosen = int(c[name])
            item[name + "_change"] = prices[active] - prices[chosen]
            item[name + "_regret"] = prices[chosen] - min(prices)
        detail.append(item)
    save(root / "benefit.tsv", detail, check)
    rows = []
    for group in ("base", "multi"):
        cases = [r for r in detail if r["group"] == group]
        scores = [r["score"] for r in cases]
        for field in ("survives", "profit", "label_advantage", "label_vs_long"):
            target = [r[field] for r in cases]
            top = [r[field] for r in cases if r["gate"]]
            rows.append(
                {
                    "group": group,
                    "field": field,
                    "positives": sum(v > 0 for v in target),
                    "auc": auc(scores, [v > 0 for v in target]),
                    "selected": len(top),
                    "correct": sum(v > 0 for v in top),
                    "total": sum(top),
                    "largest": max(top),
                    "without_largest": sum(top) - max(top),
                }
            )
        print(group, "opportunity", sum(r["opportunity"] for r in cases))
        for name in ("forecast", "local", "greedy4"):
            gains = [r[name + "_change"] for r in cases]
            gate = [r["profit"] + r[name + "_change"] for r in cases if r["gate"]]
            print(
                group,
                name,
                sum(gains),
                max(gains),
                sum(gate),
                max(gate),
                sum(gate) - max(gate),
            )
    save(root / "survival.tsv", rows, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), args.check)
