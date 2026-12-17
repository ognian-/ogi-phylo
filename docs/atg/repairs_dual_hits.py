"""Preserve one representative per exact exclusion response, with branch and root tie costs."""

import argparse
import json
from pathlib import Path

import numpy as np
from alternatives_dual import save
from construct_records_bank import decode
from turns_dual_survivors import menu


def points(root):
    group = json.loads((root / "next.json").read_text())
    return np.vstack(
        [
            decode((root / name).read_bytes(), b"POINTS2")
            for name, digest in group["panels"]
        ]
    )


def nominate(rows, pts, x):
    seen = {}
    chosen = []
    hits = np.zeros(len(pts), np.int64)
    for lower in range(0, len(rows), 1800):
        batch = rows[lower : lower + 1800]
        A, B = menu(batch)
        e = B[:, None] - A @ pts[:, :667].T
        g = B - A @ x[:667]
        valid = e > 0
        hits += valid.sum(axis=0)
        packed = np.packbits(valid, axis=1)
        for i in np.flatnonzero(valid.any(axis=1)):
            key = packed[i].tobytes()
            if key not in seen or seen[key][0] < g[i]:
                seen[key] = (g[i], lower + int(i))
    chosen = [rows[k] for gap, k in sorted(seen.values(), reverse=True)]
    return chosen, hits


def run(a):
    rows = json.loads(a.source.read_text())
    d = a.parent / "branch"
    pts = points(d)
    extras = [decode(p.read_bytes(), b"POINTS2") for p in a.points]
    pts = np.vstack([pts, *extras])
    x = np.load(d / "pass6.npz")["x"]
    picked, hits = nominate(rows, pts, x)
    print(
        "examined",
        len(rows),
        "groups",
        len(picked),
        "old",
        int(sum(hits[:1226] > 0)),
        "new",
        int(sum(hits[1226:] > 0)),
        flush=True,
    )
    ph = hits[1226:]
    for file, block in zip(a.points, extras, strict=True):
        print(file.name, int(sum(ph[: len(block)] > 0)), len(block))
        ph = ph[len(block) :]
    save(a.dest, picked)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("source", type=Path)
    p.add_argument("dest", type=Path)
    p.add_argument("points", type=Path, nargs="*")
    run(p.parse_args())
