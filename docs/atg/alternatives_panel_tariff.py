"""Pay the full measured planning fee before the temporal suffix guard decides to continue."""

import argparse
from fractions import Fraction
from pathlib import Path

from alternatives_panel_plan import CASES
from alternatives_race_guard import execute, records
from construct_panel_donors import seal
from frontier_actions import read, require, table
from reach_panel_runs import pin
from response_schedule_lock import tariff
from survive_predict import read_rows


def run(q, check):
    root = q / "panel/rescue"
    pin(root / "combined.json")
    observations, specs = records(q)
    costs = {(r["case"], r["arm"]): r for r in read_rows(q / "race/expenses.tsv")}
    frozen = {
        (r["case"], r["method"]): r
        for r in read_rows(q / "race/decisions.tsv")
        if r["cap"] == "256"
    }
    forecast = round(read(q / "race/cost.json")["cpu_s"] * 1e9 / len(CASES))
    rows = []
    for r in read_rows(root / "combined.tsv"):
        c = r["case"]
        fee = tariff(int(r["menu_ns"]) + forecast)
        before = int(r["work"]) + fee
        if int(r["trigger"]):
            require(before <= 256_000_000, "rescue does not fit")
            score = int(r["score"])
            lower = int(r["lower"])
            used = before
            witness = r["witness"]
            proof = r["proof"]
        else:
            result = execute(
                observations,
                costs,
                frozen[c, r["method"]],
                int(specs[c]["admission"]),
                Fraction(256_000_000 - fee, 1_000_000),
                "deadline",
            )
            score, lower = result["score"], result["lower"]
            used = result["used"] + fee
            witness, proof = result["witness"], result["proof"]
        rows.append(
            {
                "case": c,
                "method": r["method"],
                "tariff": fee,
                "postpaid": before,
                "prepaid": used,
                "score": score,
                "lower": lower,
                "witness": witness,
                "proof": proof,
                "score_loss": score - int(r["score"]),
                "proof_loss": int(r["lower"]) - lower,
                "overrun": max(0, used - 256_000_000),
            }
        )
    out = root / "tariff.tsv"
    table(out, rows, check=check or out.exists())
    seal(
        root / "tariff.json",
        [Path(__file__), root / "combined.json", out, q / "race/lock.json"],
        check,
    )
    for m in sorted({r["method"] for r in rows}):
        group = [r for r in rows if r["method"] == m]
        print(
            m,
            max(r["prepaid"] for r in group),
            {
                k: sum(r[k] for r in group)
                for k in (
                    "prepaid",
                    "score",
                    "lower",
                    "overrun",
                    "score_loss",
                    "proof_loss",
                )
            },
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
