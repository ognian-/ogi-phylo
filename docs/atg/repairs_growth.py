"""Enumerate square witnesses in d10 menus and recover verified supports per point."""

import argparse
import json
from pathlib import Path
from time import monotonic

import numpy as np
from construct_records import require
from construct_records_bank import decode
from cursors_dual_reprice import clean_rows, pack
from turns_branch import load
from turns_growth import screen
from turns_growth_picks import emit, pick


def main(a):
    t = monotonic()
    b, d = load(a.start)
    raw = np.load(a.raw)["raw"]
    pts = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])
    require(len(pts) <= 64 and np.all(b.objective(pts) == a.score), "panel")
    ids = clean_rows(b, a.extent)
    gap = b.rows[ids] @ pts.T - b.rhs[ids, None]
    require(gap.min() >= 0, "negative premise slack")
    slack = b.rows[ids] @ d["x"] - b.rhs[ids]
    active = np.flatnonzero(gap.min(axis=1) <= a.extra)
    active = active[np.argsort(slack[active], kind="stable")]
    rows = ids[active]
    matrix = pack(b.rows, rows)
    print("start", len(active), len(pts), round(monotonic() - t, 2), flush=True)
    n, corners = screen(raw, matrix, a.index, cap=3000000)
    print("screen", n, len(corners), round(monotonic() - t, 2), flush=True)
    np.savez(a.out.with_suffix(".npz"), ids=rows, corners=corners)
    if not len(corners):
        a.out.with_suffix(".extra").write_text("[]")
        return
    mask = (gap[active] <= a.extra) @ (1 << np.arange(len(pts), dtype=np.uint64))
    nominees, _ = pick(raw, matrix, corners, a.inv, len(pts), mask)
    hit = (nominees >= 0).all(axis=1)
    pairs = {}
    for i, j in zip(*np.nonzero(hit), strict=True):
        l, r = sorted(map(int, rows[nominees[i, :, j]]))
        pairs[l, r] = 1
    print(
        "matches",
        hit.sum(axis=0).tolist(),
        len(pairs),
        round(monotonic() - t, 2),
        flush=True,
    )
    a.out.with_suffix(".extra").write_text(json.dumps(emit(pairs, b)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["start", "raw", "index", "inv", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    cli.add_argument("--score", type=int, default=628)
    cli.add_argument("--extent", type=int, default=876707)
    cli.add_argument("--extra", type=int, default=0)
    main(cli.parse_args())
