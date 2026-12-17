"""Exploratory d7 necessity and arrival audit of a known three-row bundle."""

import argparse
import csv
import time
from pathlib import Path

import numpy as np
from foundry_face import Game, require
from foundry_signal import POLICIES
from foundry_signal_grade import publish


def run(root, check=False):
    src = root / "face" / "d7"
    out = root / "signal" / "d7"
    game = Game(src / "bank.txt")
    with (out / "paths.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    with np.load(src / "frame-000.npz") as raw:
        bundle, initial = raw["bundle"], raw["active"]
    require(bundle.tolist() == [21, 20691, 21203], "unexpected historical support")
    records = []
    for policy in POLICIES:
        frames = [r for r in rows if r["policy"] == policy]
        active = initial
        visits = {}
        for j, r in enumerate(frames):
            ids = np.array(list(map(int, r["ids"].split(","))), np.int64)
            active = np.union1d(active, ids)
            visits.update({int(i): j + 1 for i in ids})
        for i in bundle:
            reduced = active[active != i]
            t = time.process_time()
            price = (
                game.solve(reduced)[0] if i in visits else float(frames[-1]["after"])
            )
            records.append(
                {
                    "policy": policy,
                    "id": i,
                    "batch": visits.get(i, 0),
                    "all": frames[-1]["after"],
                    "without": price,
                    "elapsed_cpu": time.process_time() - t,
                }
            )
        print(
            policy,
            [(r["batch"], round(r["without"], 7)) for r in records[-3:]],
            flush=True,
        )
    publish(out / "ablate.tsv", records, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root, args.check)
