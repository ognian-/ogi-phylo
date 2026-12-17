"""Measure the donor pool and prepay the selector before starting the search."""

import argparse
from pathlib import Path
from unittest.mock import patch

import bundles_paired as prior
from construct_panel_donors import seal
from frontier_actions import digest, require, table
from futures_panel_plan import BOOT, CAP, PREDICT_NS, PREVIOUS, SEED, cases
from response_schedule import save
from response_schedule_lock import tariff
from stitches_panel_menu import Panel
from survive_predict import read_rows
from turns_race_model import opening


def run(d, check):
    root = d / "panel"
    pool = root / "paired"
    pool.mkdir(exist_ok=True)
    save(
        pool / "plan.json",
        {"seed": SEED, "cohort": d.name, "wrapper": digest(Path(__file__))},
        check,
    )
    previous = d.parents[2] / PREVIOUS
    if d.name == "base":
        with patch.object(prior, "SEED", SEED):
            prior.run(Panel(d), check)
    else:
        from futures_panel_multi import main

        main(d, check)
    fees = []
    for row in read_rows(pool / "cost.tsv"):
        fee = tariff(PREDICT_NS + int(row["process_ns"]))
        require(fee + BOOT <= CAP, "insufficient budget")
        fees.append(
            {
                "case": row["case"],
                "fee": fee,
                "menu_ns": row["process_ns"],
                "fit_ns": PREDICT_NS,
            }
        )
    require([x["case"] for x in fees] == list(cases(d)), "roster")
    table(root / "fees.tsv", fees, check=check or (root / "fees.tsv").exists())
    seal(
        root / "fees.json",
        [
            Path(__file__),
            root / "fees.tsv",
            root / "initial.json",
            pool / "lock.json",
            root / "registration.json",
        ],
        check,
    )
    entries = [
        {"case": s["case"], "arm": a, "opening": bill}
        for s in read_rows(root / "roster.tsv")
        for a, bill in opening(previous, s).items()
    ]
    path = d / "race/entries.tsv"
    table(path, entries, check=check or path.exists())
    seal(
        d / "race/opening.json",
        [root / "fees.json", path, previous / "race/opening.json"],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.q.resolve(), a.check)
