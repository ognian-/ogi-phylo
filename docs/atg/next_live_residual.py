"""Diagnose early stopping without supplying any additional feedback to search."""

import argparse
from pathlib import Path

from frontier_actions import read, require, table
from frontier_trials import data
from next_live import ORIGINAL, REPLICATION, ROSTER
from next_policy_choice import parse
from next_policy_prefix import key
from realize_geometry import literal
from survive_predict import ALL, read_rows


def diagnose(q, study, check):
    root = q / "live"
    calls = read_rows(root / "calls.tsv")
    last = {(r["case"], r["tag"]): r for r in calls}
    prefix = read(q / "policy/prefix.json")["rows"]
    report = []
    for case, record in zip(ROSTER, prefix[: len(ROSTER)], strict=True):
        donor = literal(
            (q / "fresh/physical/inputs" / case / "4.pb").read_bytes(),
            data(f"literal-{study.seed}/{case}"),
        )
        identity = key(donor.r, donor.bits, donor.genome)
        ids = [j for j, r in enumerate(record["rows"]) if r["key"] == identity]
        require(record["case"] == case and ids, "unknown arrival")
        for tag in study.tags:
            folder = root / tag / case
            model = parse(q / "policy" / tag / (case + ".model"))
            feedback = (folder / "control.feedback").read_text().splitlines()
            actual = [int(row.split()[-1]) for row in feedback]
            purchased = [r for r in calls if (r["case"], r["tag"]) == (case, tag)]
            best = min(purchased, key=lambda r: int(r["score"]))
            support = int(last[case, tag]["support"])
            kept = [i for i in range(len(model.weight)) if support & (1 << i)]
            chosen = ALL.index(best["name"])
            oracle = min(range(len(ALL)), key=actual.__getitem__)
            forecasts = model.prices[:, :, -1]
            require(
                (forecasts[ids] == forecasts[ids[0]]).all(),
                "different predictions on identical arrivals",
            )
            report.append(
                {
                    "case": case,
                    "tag": tag,
                    "calls": len(purchased),
                    "actual_donor": ids[0],
                    "retained": int(bool(set(ids) & set(kept))),
                    "remaining": len(kept),
                    "chosen": best["name"],
                    "oracle": ALL[oracle],
                    "actual_chosen": actual[chosen],
                    "actual_oracle": actual[oracle],
                    "regret": actual[chosen] - actual[oracle],
                    "predicted_chosen": int(forecasts[ids[0], chosen]),
                    "predicted_oracle": int(forecasts[ids[0], oracle]),
                    "lowest_surviving_prediction": int(forecasts[kept, oracle].min()),
                }
            )
    table(root / "residual.tsv", report, check)
    print(
        "menus",
        len(report),
        "retained",
        sum(r["retained"] for r in report),
        "misses",
        sum(r["regret"] > 0 for r in report),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    diagnose(base, ORIGINAL, args.check)
    diagnose(base / "confirm", REPLICATION, args.check)
