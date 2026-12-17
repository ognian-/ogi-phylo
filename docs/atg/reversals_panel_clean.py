"""Pay the original long protocol directly on a corrected installation in a fresh archive."""

from pathlib import Path
from unittest.mock import patch

import reversals_panel_live as dispatch
from construct_panel_donors import seal
from frontier_actions import require
from reversals_panel_start import parser


def run(h, pre, cpus, check):
    require(
        not (h / "reason.json").exists(),
        "use the reissue driver on the original evidence",
    )
    seal(
        h / "authorization.json",
        [
            Path(__file__).resolve(),
            h / "registered.json",
            h / "amendment.json",
            h / "race/lock.json",
            pre / "bin/larch3",
            pre / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    with patch.object(dispatch, "install", lambda p: pre):
        dispatch.run(h, cpus, True, check)
    seal(
        h / "complete.json",
        [h / "authorization.json", h / "long/paid.json", h / "long/launch.json"],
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
