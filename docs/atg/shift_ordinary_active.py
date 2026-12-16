"""Exploratory witness-selection sensitivity. Start from the accepted neutral tree alone."""

import argparse
from pathlib import Path

import shift_ordinary as short
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require
from geo_actions import affinity
from response_schedule import save
from survive_predict import read_rows


def main(q, cpus, check):
    root = q / "ordinary/matched"
    install = q / "window/install"
    for path in (root / "start.json", root / "grade.json"):
        for name, value in read(path).items():
            require(digest(Path(name)) == value, "changed paired launch")
    rows = read_rows(short.INTERVALS)
    matched = [r for r in read_rows(root / "summary.tsv") if r["mode"] == "neutral"]
    require(
        [r["case"] for r in rows] == [r["case"] for r in matched]
        and all(
            r["accepted"] == "1" and r["start"] == r["admission"] == r["donor"]
            for r in matched
        ),
        "all cases required",
    )
    base = root / "active"
    base.mkdir(exist_ok=True)
    sources = {
        r["case"]: root / "neutral" / r["case"] / "run/construct-000000.pb"
        for r in rows
    }
    save(
        base / "plan.json",
        {
            "settings": short.SETTINGS,
            "purpose": "Sensitivity after observed unchanged witness. Replace each historical singleton by its accepted equal-price donor. Retain every original owner externally. No original alternatives imported in this reset.",
        },
        check,
    )
    seal(
        base / "start.json",
        [Path(__file__), root / "grade.json", base / "plan.json", *sources.values()],
        check,
    )
    lanes(
        rows,
        cpus,
        lambda row, cpu: short.run_one(
            base, install, sources[row["case"]], row, cpu, check
        ),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
