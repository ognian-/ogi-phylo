"""Reconstruct the archived d10 final system and its 61 exact assignments."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from bundles_integer import problem
from construct_records_bank import Bank, decode
from foundry_face import digest, require
from scipy.sparse import load_npz, save_npz

PREVIOUS = "atg-alternatives.IorJGfXi"
HERE = "atg-cursors.dIplKHsI"


def bank(folder):
    return Bank(
        667, 375, load_npz(folder / "rows.npz"), np.load(folder / "rhs.npy"), {}
    )


def recover(root, folder):
    t = time.process_time()
    src = root / PREVIOUS
    p = src / "branch/pfinal.points"
    pts = decode(p.read_bytes(), b"POINTS2")
    folder.mkdir(exist_ok=True, parents=True)
    b, s, _, d = problem(root / HERE / "dual", src / "growth/final")
    require(
        b.rows.shape == (821415, 1441) and pts.shape == (61, 1441), "d10 final state"
    )
    require(
        np.all(b.verify(pts) == 625)
        and len(np.unique(pts[:, :667], axis=0)) == len(pts),
        "historical witnesses",
    )
    columns = np.flatnonzero(np.ptp(pts, axis=0))
    require(columns.max() < 667 and len(columns) == 17, "fixed occurrence assignment")
    save_npz(folder / "rows.npz", b.rows, compressed=False)
    np.save(folder / "rhs.npy", b.rhs)
    np.savez(
        folder / "base.npz",
        points=pts,
        cols=columns,
        raw=s.raw,
        x=d["x"],
        paid=d["active"][d["y"] > 1e-9],
    )
    stats = {
        "sha": digest(p),
        "shape": list(b.rows.shape),
        "variable": columns.tolist(),
        "cpu": time.process_time() - t,
    }
    save(folder / "cache.json", stats)
    print(stats, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    recover(a.root, a.folder)
