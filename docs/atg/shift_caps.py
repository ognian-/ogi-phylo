"""Measure eight paid jobs on the historical trees with capped early paths."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes
from frontier_actions import require, table
from geo_actions import affinity
from shift_ordinary import HISTORY, INTERVALS, SETTINGS, run_one
from shift_ordinary_grade import grade
from survive_predict import read_rows


def measure(q, tag, cpus, check):
    args = list(SETTINGS)
    for option, n in (("--rounds", 4), ("--search-seconds", 60), ("--seconds", 300)):
        args[args.index(option) + 1] = str(n)
    if tag != "ordinary":
        args += ["--paths-after", "0", "--path-work", str(int(tag) * 1000000)]
    base = q / "caps" / tag

    def trial(row, cpu):
        source = q.parent / HISTORY / "natural" / row["case"] / "run/witness.pb"
        run_one(base, q / "final/install", source, row, cpu, check)
        data, steps = grade(base, row, tag)
        require(data["jobs"] == 8, "incomplete comparison")
        return data, steps

    original = SETTINGS.copy()
    try:
        SETTINGS[:] = args
        results = lanes(read_rows(INTERVALS), cpus, trial)
    finally:
        SETTINGS[:] = original
    table(
        base / "outcomes.tsv",
        [row for row, _ in results],
        check=check or (base / "outcomes.tsv").exists(),
    )
    table(
        base / "jobs.tsv",
        [job for _, jobs in results for job in jobs],
        check=check or (base / "jobs.tsv").exists(),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for arm in ("1", "5", "ordinary"):
        measure(args.archive.resolve(), arm, affinity(args.cpus), args.check)
