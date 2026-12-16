"""One checked wide admission per founder, shared by every downstream experiment."""

import argparse
from pathlib import Path
from unittest.mock import patch

import shift_confirm_prefix as prefix
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from resume_panel import SEED
from survive_predict import read_rows


def execute(q, cpus, check):
    root = q / "policy"
    path = q / "panel/snapshots.tsv"
    rows = read_rows(path)
    require(
        len(rows) == len({r["case"] for r in rows}) == 64
        and all(r["candidate_id"] == "hold" for r in rows),
        "hold roster",
    )
    install = q.parent / "atg-shift.vh99z6DD/final/install"
    start = q / "panel/start.json"
    for name, value in read(start).items():
        require(digest(Path(name)) == value, "changed registration")
    seal(
        root / "prefix.json",
        [
            root / "plan.json",
            path,
            start,
            install / "bin/larch3",
            install / "share/larch3/larch3_joint_replay.py",
            Path(__file__),
            Path(prefix.__file__),
        ],
        check,
    )
    with patch.multiple(prefix, PLAN={"seed": SEED}, previous=lambda _: install):
        results = lanes(rows, cpus, lambda row, cpu: prefix.obtain(q, row, cpu, check))
    out = root / "roster.tsv"
    table(out, results, check=check or out.exists())
    print(out, len(results), digest(out))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
