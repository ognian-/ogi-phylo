"""Exploratory one-slice control with proof preflight, sharing the historical roster."""

import argparse
from pathlib import Path
from unittest.mock import patch

import shift_ordinary as short
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require
from geo_actions import affinity
from response_schedule import save
from survive_predict import read_rows


def settings():
    options = list(short.SETTINGS)
    for name, value in (("--rounds", "1"), ("--slice-jobs", "13")):
        options[options.index(name) + 1] = value
    return [
        *options,
        "--proof-preflight",
        "--proof-total-work",
        "1",
        "--verify-total-work",
        "1",
    ]


def main(q, cpus, check):
    old = q.parent / short.HISTORY
    root = q / "ordinary"
    start = root / "start.json"
    files = [Path(__file__), start]
    for path, code in read(start).items():
        require(digest(Path(path)) == code, ("historical pin", path))
    rows = read_rows(short.INTERVALS)
    base = root / "long"
    base.mkdir(exist_ok=True)
    save(
        base / "plan.json",
        {
            "settings": settings(),
            "goal": "Capture deeper ordinary producers in a single uninterrupted session. Preflight both proofs and verification. Include all ten owners, disabled submission of new proofs, explicit skipped or capped prefixes.",
        },
        check,
    )
    seal(base / "start.json", [*files, base / "plan.json"], check)

    def launch(row, cpu):
        source = old / "natural" / row["case"] / "run/witness.pb"
        return short.run_one(base, old / "sparse/install", source, row, cpu, check)

    with patch.object(short, "SETTINGS", settings()):
        lanes(rows, cpus, launch)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
