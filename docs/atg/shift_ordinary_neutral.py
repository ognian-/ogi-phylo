"""Exploratory equal-price admission and same-build ordinary recheck on d1–d10."""

import argparse
from pathlib import Path
from unittest.mock import patch

import shift_ordinary as short
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require
from geo_actions import affinity
from response_schedule import save
from survive_predict import read_rows

EXTRA = ["--construct", "neutral", "--construct-work", "2000000000"]


def main(q, cpus, check):
    root = q / "ordinary"
    start = root / "start.json"
    install = q / "window/install"
    for path, code in read(start).items():
        require(digest(Path(path)) == code, ("historical pin", path))
    rows = read_rows(short.INTERVALS)
    base = root / "matched"
    base.mkdir(exist_ok=True)
    save(
        base / "plan.json",
        {
            "settings": short.SETTINGS,
            "neutral": EXTRA,
            "scope": "Exploratory neutral import and ordinary replay on the same installed binary. No outcome exclusions. Count equal-cost offers, committed admissions, score reversals and all additional work.",
        },
        check,
    )
    seal(
        base / "start.json",
        [
            Path(__file__),
            start,
            base / "plan.json",
            install / "bin/larch3",
            install / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    for mode, extra in (("neutral", EXTRA), ("ordinary", [])):

        def launch(row, cpu, mode=mode):
            source = (
                q.parent / short.HISTORY / "natural" / row["case"] / "run/witness.pb"
            )
            return short.run_one(base / mode, install, source, row, cpu, check)

        print(mode, flush=True)
        with patch.object(short, "SETTINGS", [*short.SETTINGS, *extra]):
            lanes(rows, cpus, launch)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
