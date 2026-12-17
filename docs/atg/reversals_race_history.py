"""Reconstruct the physical prefix of both historical forced cohorts, then join labels."""

import argparse
from pathlib import Path
from time import process_time_ns

from alternatives_rights import read_rows
from frontier_actions import read, require, write
from preserve_race_lock import seal
from reversals_race_geometry import make
from stitches_rights import fee, owner

OLD = "atg-futures.nXwQj86H"
SIZES = {"base": 64, "multi": 16}


def members():
    for g, n in SIZES.items():
        for i in range(n):
            yield g, f"test-{i:03d}"


def sources(*names):
    return [Path(__file__).with_name(k + ".py").resolve() for k in names]


def store(path, value, check):
    if not check and not path.exists():
        write(path, value)
    require(read(path) == value, "stored data changed")


def history(r, check):
    root = r / "race"
    old = r.parent / OLD
    files = [
        root / "plan.json",
        Path(__file__).resolve(),
        *sources(
            "reversals_race_geometry",
            "futures_tail_paths",
            "preserve_rights_nni",
            "phase_tie_repair",
            "repairs_rights",
            "reversals_panel_start",
            "futures_tail_fit",
            "preserve_race_lock",
        ),
    ]
    train = []
    start = process_time_ns()
    fees = []
    for study, seed in (("tail", 7719464), ("hold", 7719465)):
        table = old / study / "live.tsv"
        files.append(table)
        trials = {(*owner(a), a["policy"]): a for a in read_rows(table)}
        for g, c in members():
            a, b = [trials[g, c, m] for m in ("0100", "0111")]
            require(
                a["spent"] == b["spent"] and a["alignment"] == b["alignment"],
                "paired trial",
            )
            tic = process_time_ns()
            v = make(Path(a["folder"]), seed, g, c, files)
            fees.append(fee(process_time_ns() - tic))
            v["target"] = int(a["price"]) - int(b["price"])
            train.append(v)
            if len(train) % 20 == 0:
                print(study, len(train), max(fees), flush=True)
    record = root / "train.json"
    store(record, train, check)
    cost = root / "training_cpu.json"
    if not check and not cost.exists():
        write(
            cost, {"ns": process_time_ns() - start, "max": max(fees), "work": sum(fees)}
        )
    seal(root, [*files, record, cost], "training", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    history(args.r.resolve(), args.check)
