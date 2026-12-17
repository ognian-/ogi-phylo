"""Cross-price checked inequality pools on the recorded d10 panels."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode


def score(z, p):
    a, d, r, t = z
    require(len(a) == len(d) == 3 and r >= 2 and t == "f", "split claim")
    weights = (1, 1, 1) if r == 2 else (3, 2, 2)
    return sum(
        w * (p[:, ss].sum(1) - floor)
        for ss, floor, w in zip(a, d, weights, strict=True)
    ) - (r if r == 2 else 2 * r)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("sources", nargs="*", default=["first", "hold", "table", "still"])
    a = cli.parse_args()
    root = a.archive
    menus = [json.loads((a.out / (name + ".json")).read_text()) for name in a.sources]
    print("menus", a.sources, "sizes", list(map(len, menus)), flush=True)
    for point in [
        "last",
        "distant",
        "extent",
        "hold",
        "one",
        "still",
        "left",
        "nearest629",
        "fixed",
    ]:
        folder = (
            root / "branch"
            if point != "last"
            else root.parent / "atg-repairs.F9LZ0XcE/branch"
        )
        paths = sorted(folder.glob(point + ".*points"))
        if not paths:
            paths = [folder / (point + ".point")]
        if not paths[0].exists():
            continue
        p = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in paths])
        require((p[:, :667].sum(1) == 253).all(), "628 challenge")
        h = [
            np.any(np.array([score(z, p) < 0 for z in pool]), axis=0) for pool in menus
        ]
        print(
            point,
            len(p),
            [int(k.sum()) for k in h],
            int(np.any(h, axis=0).sum()),
            flush=True,
        )
