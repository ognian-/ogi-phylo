"""Limit slower d3 and d4 face sequences to four frames without editing the rankers."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from foundry_signal import run


def prefix(root, case, check):
    src = root.resolve() / "face" / case
    with TemporaryDirectory() as temp:
        stage = Path(temp)
        dst = stage / "face" / case
        dst.mkdir(parents=True)
        for file in ("bank.txt", *[f"frame-{i:03}.npz" for i in range(4)]):
            (dst / file).symlink_to(src / file)
        (dst / "trajectory.json").write_text(json.dumps({"frame_limit": 4}))
        (stage / "signal").symlink_to(
            root.resolve() / "signal", target_is_directory=True
        )
        run(stage, case, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("cases", nargs="+", choices=("d3", "d4"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for case in args.cases:
        prefix(args.root, case, args.check)
