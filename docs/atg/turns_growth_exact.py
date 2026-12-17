"""Recover the cheapest tight partner on each side per historical assignment."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require
from cursors_dual_reprice import clean_rows, pack
from turns_growth_picks import data, emit, pick


def main(a):
    b, pts, x = data(a.start, a.points)
    raw = np.load(a.raw)["raw"]
    d = np.load(a.archive)
    gap = b.rows @ pts.T - b.rhs[:, None]
    ids = clean_rows(b, a.extent)
    require(
        np.array_equal(ids[gap[ids].min(axis=1) == 0], d["ids"]), "different tight menu"
    )
    slack = b.rows @ x - b.rhs
    rows = d["ids"][np.argsort(slack[d["ids"]], kind="stable")]
    mask = (gap[rows] == 0) @ (1 << np.arange(len(pts), dtype=np.uint64))
    nominees, _ = pick(raw, pack(b.rows, rows), d["corners"], a.lib, len(pts), mask)
    hit = (nominees >= 0).all(axis=1)
    pairs = {}
    for i, j in zip(*np.nonzero(hit), strict=True):
        l, r = sorted(map(int, rows[nominees[i, :, j]]))
        pairs[l, r] = 1
    print("hits", hit.sum(axis=0).tolist(), "pairs", len(pairs), flush=True)
    a.out.write_text(json.dumps(emit(pairs, b)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["start", "raw", "points", "lib", "archive", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--extent", type=int, default=876707)
    main(cli.parse_args())
