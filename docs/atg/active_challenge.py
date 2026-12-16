"""Cross-price checked d10 assignments against independent native continuation banks."""

import argparse
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from construct_records import encode, require, sha


def cross(root, names):
    p = root / "parity"
    v = p / "retest-follow"
    files = [
        p / "actual-610.point",
        p / "compact-610.point",
        v / "floor-620.point",
        *(v / f"follow-{i}-620.point" for i in range(3)),
    ]
    points = np.vstack([banks.decode(path.read_bytes(), b"POINTS2") for path in files])
    old = banks.load(p / "step1.bank")
    owners = root.parent / "atg-memory.Vqv2L2c4/release/native-d10"
    evidence = {"points": {f.name: sha(f.read_bytes()) for f in files}, "banks": {}}
    for t in names:
        folder = root / "connect" / t
        for f in ("prior.txt", "source.pb"):
            require(
                (folder / f).read_bytes() == (owners / f).read_bytes(), "changed source"
            )
        path = folder / "bank.txt"
        bank = banks.load(path)
        # All rows are in the same original column domain, uncompressed.
        require(
            bank.sites == 667
            and bank.columns == 1441
            and bank.base == 375
            and old.labels == bank.labels,
            "column order",
        )
        require(
            bank.objective(points).tolist() == [610, 610, 620, 620, 620, 620],
            "objectives",
        )
        slack = bank.evaluate(points)
        prefix, *tail = path.read_bytes().splitlines()
        recipes = tail[len(bank.rhs) :]
        require(
            len(recipes) == len(bank.rhs) == sum(map(int, prefix.split()[-2:])), "shape"
        )
        rows = {}
        for file, col in zip(files, slack.T, strict=True):
            ids = np.flatnonzero(col < 0)
            rows[file.name] = {
                "violations": len(ids),
                "max_deficit": -int(col.min(initial=0)),
                "examples": [
                    [int(i), int(-col[i]), recipes[i].decode()] for i in ids[:3]
                ],
            }
        evidence["banks"][t] = {
            "hash": sha(path.read_bytes()),
            "n": len(recipes),
            "tests": rows,
        }
        print(t, len(recipes), [r["violations"] for r in rows.values()], flush=True)
    return encode(evidence)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("names", nargs="+")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    log = args.root / "connect/challenges.json"
    grade = cross(args.root, args.names)
    if args.check:
        require(log.read_bytes() == grade, "changed challenges")
    else:
        with log.open("xb") as stream:
            stream.write(grade)
