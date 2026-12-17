"""Grade h cuts without counting overlap with other rule families."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode


def chunks(path):
    names = [path.with_suffix(".points")]
    i = 1
    while (f := path.parent / f"{path.name}.{i}.points").exists():
        names.append(f)
        i += 1
    return np.vstack([decode(f.read_bytes(), b"POINTS2") for f in names])


def score(targets, menu):
    require((targets[:, :667].sum(axis=1) == 253).all(), "d10 score")
    return np.array(
        [
            W * (targets[:, s].sum(axis=1) - b) + targets[:, I].sum(axis=1) < W
            for s, b, I, W in menu
        ]
    )


def main(a):
    menus = [json.loads(f.read_bytes()) for f in a.menus]
    cohorts = [
        ("last", a.previous / "last"),
        ("base", a.current / "base"),
        ("extent", a.current / "extent"),
        ("hold", a.current / "hold"),
        ("one", a.current / "one"),
        ("left", a.current / "left"),
    ]
    for name, p in cohorts:
        x = chunks(p)
        local = [score(x, m).any(axis=0) for m in menus]
        print(
            name,
            len(x),
            [int(y.sum()) for y in local],
            int(np.vstack(local).any(axis=0).sum()),
        )
    fresh = decode((a.current / "distant.point").read_bytes(), b"POINTS2")
    print("distant", [int(score(fresh, m).any()) for m in menus])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["previous", "current"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    main(cli.parse_args())
