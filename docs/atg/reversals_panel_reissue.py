"""Reissue all long sessions on a corrected regional-cursor build, retaining original data."""

from pathlib import Path
from unittest.mock import patch

import reversals_panel_live as dispatch
from construct_panel_donors import seal
from frontier_actions import read, require
from response_schedule import save
from reversals_panel_start import parser


def run(h, pre, cpus, check):
    root = h
    old = h / "diagnostic" / "long"
    reason = root / "reason.json"
    save(
        reason,
        {
            "scope": "Reissue all 160 long routes, preserving original paid openings, schedules, policy orders, limits and tariffs. No carry of prior long outcomes. Retain the interrupted first dispatch outside the comparison.",
            "reason": "Regional basis did not reproduce agreed TOTAL on a selected cursor above the chart after twelve jobs.",
            "build": str(pre),
        },
        check,
    )
    failed = sorted((old / "live").glob("*/*/*/solve.json"))
    require(any(read(p)["returncode"] == 2 for p in failed), "missing failure fixture")
    files = [
        Path(__file__).resolve(),
        h / "registered.json",
        h / "amendment.json",
        old / "launch.json",
        old / "schedule.tsv",
        reason,
        pre / "bin/larch3",
        pre / "share/larch3/larch3_joint_replay.py",
        *failed,
        *[f.parent / "solve.stderr" for f in failed],
    ]
    seal(root / "authorization.json", files, check)
    with patch.object(dispatch, "install", lambda p: pre):
        dispatch.run(root, cpus, True, check)
    require(
        (root / "long/schedule.tsv").read_bytes()
        == (old / "schedule.tsv").read_bytes(),
        "changed grant schedule",
    )
    seal(
        root / "complete.json",
        [
            root / "authorization.json",
            root / "long/paid.json",
            root / "long/launch.json",
        ],
        check,
    )


if __name__ == "__main__":
    cli = parser()
    cli.add_argument("install", type=Path)
    a = cli.parse_args()
    run(
        a.archive.resolve(),
        a.install.resolve(),
        list(map(int, a.cpus.split(","))),
        a.check,
    )
