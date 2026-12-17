"""Concordance and paired timing forecast checks against panel replays."""

import argparse
from pathlib import Path

import numpy as np
from bundles_clock import METHODS
from bundles_clock_grade import interval
from frontier_actions import require, table
from survive_predict import read_rows


def validate(r):
    root = r / "clock"
    totals = {x["method"]: x for x in read_rows(r / "panel/totals.tsv")}
    for x in read_rows(root / "selection.tsv"):
        m = x["method"]
        if m not in METHODS:
            continue
        cap = x["cap"]
        key = "score" + ("" if cap == "full" else cap)
        require(
            int(x["net"]) == int(totals["leader"][key]) - int(totals[m][key]),
            "panel discrepancy",
        )
        require(x["discarded"] == totals[m]["discarded"], "discarded costs")
    menu = read_rows(root / "ranking.tsv")

    def values(k):
        return [r for r in menu if r["method"] == k]

    ref = values("current")
    rows = []
    for name in sorted({x["method"] for x in menu}):
        scored = values(name)
        valid = [x for x in scored if x["accuracy"]]
        diff = [
            float(base["regret"]) - float(x["regret"])
            for x, base in zip(scored, ref, strict=True)
        ]
        rows.append(
            {
                "method": name,
                "orderable": len(valid),
                "agreement": float(np.mean([float(x["accuracy"]) for x in valid])),
                "changed": sum(
                    x["parent"] != y["parent"] for x, y in zip(scored, ref, strict=True)
                ),
                "regret": sum(float(x["regret"]) for x in scored),
                **interval(diff),
            }
        )
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    r = args.r.resolve()
    table(r / "clock/concordance.tsv", validate(r), args.check)
