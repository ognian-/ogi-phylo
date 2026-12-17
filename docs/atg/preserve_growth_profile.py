"""Cross-price complete integer assignments on added projection menus."""

import argparse
import json
from pathlib import Path

import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import incidence


def profile(a):
    points = banks.decode(a.points.read_bytes(), b"POINTS2")
    wire.require(
        points.shape[1] == 1441
        and np.min(points) >= 0
        and np.max(points) <= banks.WIRE_MAX
        and np.all(np.isin(points[:, :667].sum(axis=1) + 375, [624, 625])),
        "expected d10 624 or 625 full assignments",
    )
    if a.output:
        wire.require(not a.output.exists(), "output already exists")
    union = {}
    for path in a.menus:
        menu = json.loads(path.read_text())
        if not menu:
            continue
        wire.require(
            all(type(v) is int and all(type(j) is int for j in r) for r, v in menu),
            "expected integer coordinates and debits",
        )
        rows = [tuple(r) for r, _ in menu]
        amounts = np.array([v for _, v in menu], dtype=np.int64)
        for key, v in zip(rows, amounts, strict=True):
            wire.require(
                len(key) >= 2
                and len(key) <= 32
                and sorted(set(key)) == list(key)
                and min(key) >= 0
                and max(key) < 667
                and 0 < v < 2**31,
                "invalid site support",
            )
            union[key] = max(int(v), union.get(key, 0))
        slack = incidence(rows, 667) @ points[:, :667].T - amounts[:, None]
        misses = np.sum(slack < 0, axis=0)
        print(
            path.name,
            len(menu),
            int(np.min(misses)),
            int(np.max(misses)),
            int(sum(misses == 0)),
            int(np.max(np.sum(slack < 0, axis=1))),
            flush=True,
        )
    rhs = np.array(list(union.values()), dtype=np.int64)
    slack = incidence(list(union), 667) @ points[:, :667].T - rhs[:, None]
    misses = (slack < 0).sum(axis=0)
    print("joint", len(rhs), len(points), list(map(int, misses)), flush=True)
    if a.output and np.any(misses == 0):
        a.output.write_bytes(banks.wire(points[misses == 0]))
    return misses


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("points", type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    cli.add_argument("--output", type=Path)
    profile(cli.parse_args())
