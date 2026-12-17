"""Reissue selected raw-trajectory duals from known rows with native replay."""

import argparse
import csv
from pathlib import Path

import numpy as np
from foundry_face import ARCHIVE, require
from foundry_face_native import run
from foundry_signal import POLICIES, QUOTA


def prepare(root, case, policy, check=False):
    target = root / "signal" / f"{policy}-proof" / case
    src = root / "face" / case
    active = np.load(src / "initial.npy")
    with (root / "signal" / case / "paths.tsv").open() as stream:
        chosen = [
            v for v in csv.DictReader(stream, delimiter="\t") if v["policy"] == policy
        ]
    require(len(chosen) == 4, "incomplete trajectory")
    for j, row in enumerate(chosen):
        ids = np.array(list(map(int, row["ids"].split(","))), np.int64)
        require(
            len(np.setdiff1d(ids, active)) == QUOTA and int(row["frame"]) == j,
            "slot drift",
        )
        active = np.union1d(active, ids)
    if not check:
        target.mkdir(parents=True)
        (target / "bank.txt").symlink_to((src / "bank.txt").resolve())
        np.save(target / "end.npy", active)
    require(
        np.array_equal(np.load(target / "end.npy"), active)
        and (target / "bank.txt").samefile(src / "bank.txt"),
        "wrong catalog or state",
    )
    return target.parent


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("case", choices=("d7", "d10"))
    cli.add_argument("policies", nargs="+", choices=POLICIES)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.archive = args.source.parent
    args.binary = args.archive / ARCHIVE / "release/install/bin/larch3"
    for policy in args.policies:
        args.root = prepare(args.source, args.case, policy, args.check)
        print(policy, flush=True)
        run(args, args.case, "end")
