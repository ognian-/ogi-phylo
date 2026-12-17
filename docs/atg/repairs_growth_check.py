"""Measure exact panel exclusion by pairs with repeated sites and check all response classes."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode
from turns_growth_check import verify


def panel(root):
    paths = [root / "next.points", *(root / f"next.{i}.points" for i in range(1, 20))]
    pts = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in paths])
    origins = decode((root / "final.points").read_bytes(), b"POINTS2")
    sites = np.array(json.loads((root / "family.json").read_text())["sites_zero_based"])
    require(
        len(pts) == 1226
        and np.all(pts[:, :667].sum(axis=1) == 253)
        and len(origins) == 24
        and len(sites) == 45,
        "roster",
    )
    return pts, origins, sites


def evaluate(rows, pts):
    return np.array(
        [
            v + u + k - pts[:, x].sum(axis=1) - pts[:, y].sum(axis=1)
            for i, j, k, u, v, x, y in rows
        ]
    )


def main(a):
    pts, org, sites = panel(a.root)
    product = np.repeat(org, len(sites), axis=0)
    product[np.arange(len(product)), np.tile(sites, len(org))] += 1
    vectors = np.vstack([pts, product])
    best = {}
    covered = np.zeros(len(vectors), bool)
    for f in a.menus:
        rows = json.loads(f.read_text())
        local = np.zeros(len(vectors), bool)
        hits = np.zeros(len(rows), int)
        for start in range(0, len(rows), 512):
            chunk = rows[start : start + 512]
            margin = evaluate(chunk, vectors)
            active = margin > 0
            local |= active.any(axis=0)
            hits[start : start + len(chunk)] = active[:, : len(pts)].sum(axis=1)
            for i in np.flatnonzero(active.any(axis=1)):
                key = np.packbits(active[i]).tobytes()
                best.setdefault(key, chunk[i])
        covered |= local
        grid = local[len(pts) :].reshape(len(org), len(sites))
        print(
            f.name,
            len(rows),
            int(sum(hits > 0)),
            hits.max(initial=0),
            int(local[: len(pts)].sum()),
            int(covered[: len(pts)].sum()),
            int(grid.sum()),
            grid.sum(axis=1).tolist(),
            len(best),
            flush=True,
        )
    (a.out.with_suffix(".extra")).write_text(json.dumps(list(best.values())))
    if a.source:
        verify(a.binary, a.source, a.out, list(best.values()))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    for name in ["binary", "source"]:
        cli.add_argument("--" + name, type=Path)
    main(cli.parse_args())
