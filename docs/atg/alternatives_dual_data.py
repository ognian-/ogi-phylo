"""Reconstruct the archived d10 benchmark for prospective price and replacement tests."""

import argparse
import time
from pathlib import Path

import numpy as np
from bundles_integer import problem
from construct_records_bank import Bank, decode
from foundry_face import require
from scipy.sparse import load_npz, save_npz

HISTORY = "atg-preserve.NpNf9xFy"
HERE = "atg-alternatives.IorJGfXi"


def old(root):
    return root / HISTORY


def p0(root):
    hist = old(root) / "growth"
    return np.vstack(
        [
            decode((hist / (label + ".point")).read_bytes(), b"POINTS2")
            for label in ("meta", "push0")
        ]
    )


def load(folder):
    return Bank(
        667,
        375,
        load_npz(folder / "pair0-matrix.npz"),
        np.load(folder / "pair0-rhs.npy"),
        {},
    )


def build(root, folder):
    t = time.process_time()
    folder.mkdir(exist_ok=True, parents=True)
    b, s, recipes, d = problem(root / HERE / "dual", old(root) / "growth/pair0")
    require(
        len(b.rhs) == 599916 and len(recipes) > 0 and np.all(b.verify(p0(root)) == 625),
        "pair0 benchmark",
    )
    print("validated", len(b.rhs), time.process_time() - t, flush=True)
    np.savez(
        folder / "state.npz",
        x=d["x"],
        paid=d["active"][d["y"] > 1e-9],
        prices=d["y"][d["y"] > 1e-9],
        raw=s.raw,
        labels=np.array(sorted([k, l, v] for (k, l), v in b.labels.items())),
    )
    save_npz(folder / "pair0-matrix.npz", b.rows, compressed=False)
    np.save(folder / "pair0-rhs.npy", b.rhs)
    print("cached", time.process_time() - t, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    build(a.root, a.folder)
