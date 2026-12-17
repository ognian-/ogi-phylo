"""Prepay a fixed prediction reserve before any opening."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from response_schedule_lock import tariff
from stitches_panel_plan import BOOT, CAP, CASES, PREDICT_NS
from survive_predict import read_rows


def run(d, check):
    root = d / "panel"
    locks = [
        root / "paired/lock.json",
        root / "initial.json",
        root / "registration.json",
    ]
    for path in locks:
        pin(path)
    price = PREDICT_NS // len(CASES)
    rows = []
    for r in read_rows(root / "paired/cost.tsv"):
        menu = int(r["process_ns"])
        fee = tariff(menu + price)
        require(fee + BOOT <= CAP, "initial cap plus tariff exceeds total")
        rows.append({"case": r["case"], "fee": fee, "menu_ns": menu, "fit_ns": price})
    require([r["case"] for r in rows] == list(CASES), "incomplete tariff")
    path = root / "fees.tsv"
    if not check and not path.exists():
        temp = path.with_suffix(".tmp")
        table(temp, rows)
        temp.replace(path)
    table(path, rows, check=True)
    seal(
        root / "fees.json",
        [
            *locks,
            path,
            Path(__file__),
            Path(__file__).with_name("stitches_panel_menu.py"),
        ],
        check,
    )
    print("tariff", sum(r["fee"] for r in rows), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
