"""Recompute the random draw and every frozen decision before unblinding actual trajectories."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from unittest.mock import patch

import memory_panel_audit as audit
import memory_panel_lock as forecast
from active_panel_plan import MODELS, SEED
from active_panel_runs import cohort, jobs
from active_panel_sample import proposals
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def validate(u, check):
    root = u / "panel"
    t = u / "temporal"
    files = [
        root / "sample.json",
        root / "controls-launch.json",
        root / "choices-launch.json",
        t / "lock.json",
    ]
    for f in files:
        pin(f)
    frozen = read(files[-1])
    for f in (root / "sample.tsv", t / "decisions.tsv", t / "predictions.tsv"):
        require(frozen[str(f)] == digest(f), "incomplete forecast lock")
        files.append(f)
    roster, _ = cohort(u)
    offers = [r for _, r in proposals(u, roster, True)]
    with patch.object(forecast, "MODELS", MODELS):
        chosen = forecast.validate(
            roster,
            offers,
            read_rows(t / "predictions.tsv"),
            read_rows(t / "decisions.tsv"),
        )
    seal(root / "blind.json", [*files, Path(__file__), Path(forecast.__file__)], check)
    print(
        "checked",
        len(offers),
        "sampled",
        len(chosen),
        "nominated",
        digest(root / "blind.json"),
        flush=True,
    )


def inspect(packet):
    row, jobs = audit.inspect(packet)
    row["seed"] = SEED
    return row, jobs


def main(u, workers, check):
    root = u / "panel"
    validate(u, check)
    with patch.object(audit, "jobs", jobs):
        tasks = list(audit.packets(u))
    with ProcessPoolExecutor(workers) as pool:
        results = list(pool.map(inspect, tasks, chunksize=4))
    rows = [r for r, _ in results]
    audit.validate(rows)
    require(
        len(rows) == 4 * (64 + len(read_rows(root / "sample.tsv"))), "crossed sample"
    )
    paths = [
        root / "blind.json",
        root / "controls-calls.tsv",
        root / "choices-calls.tsv",
        Path(__file__),
        Path(audit.__file__),
        Path(audit.reach_panel_audit.__file__),
        Path(__file__).with_name("shift_policy_audit.py"),
    ]
    for name, batch in (
        ("jobs", [item for _, records in results for item in records]),
        ("history", rows),
    ):
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        paths.append(path)
        print(path, len(batch), digest(path), flush=True)
    seal(root / "audit.json", paths, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument(
        "--lock",
        action="store_true",
        help="Verify all forecasts before a suffix file is opened.",
    )
    cli.add_argument("--workers", type=int, default=4)
    args = cli.parse_args()
    if args.lock:
        validate(args.archive.resolve(), args.check)
    else:
        main(args.archive.resolve(), args.workers, args.check)
