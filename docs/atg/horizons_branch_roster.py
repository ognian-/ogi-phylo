"""Freeze d10 pricing panels and held-out higher-layer transfer checks."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from stitches_branch import output, panel, read


def domain(root):
    files = [
        root / ("remaining" + (f".{i}" if i else "") + ".points") for i in range(56)
    ]
    return panel(files)


def build(old, out, anchor):
    t = np.loadtxt(anchor, dtype=np.int64)
    live = panel([old / "live.points"])
    ids = read(old / "expand.json")["E4"]
    X = domain(old)
    require(len(live) == 58 and len(ids) == 14 and len(X) == 3576, "extent")
    prev = read(old / "recheck.json")
    oldid = np.array([i for i in prev["linear_ids"] if i >= 127])
    occupied = np.isin(oldid, prev["offline_ids"])
    packed = read(old.parent / "dual/remaining.json")
    occupied[list(map(int, packed))] = False
    d = X[:, :667] - t
    E = d.clip(min=0).sum(axis=1)
    primary = occupied & (E == 5) & (d[:, 410] > 0) & (d[:, 542] < 0) & (d[:, 611] < 0)
    rng = np.random.default_rng(591823)
    idx = np.arange(len(X))
    keys = {
        "late": idx[-128:],
        "e5": np.flatnonzero(primary)[:64],
        "test": sorted(
            rng.choice(
                np.flatnonzero(occupied & ~primary & (idx < len(X) - 128)),
                64,
                replace=False,
            )
        ),
        "other": np.flatnonzero(occupied & (E == 5) & (d[:, 542] >= 0))[:64],
    }
    print(
        "surviving",
        occupied.sum(),
        "common",
        primary.sum(),
        "E5",
        np.sum(occupied & (E == 5)),
    )
    report = {"live": ids, "pool": np.flatnonzero(occupied).tolist()}
    output(out / "live", live[ids])
    for name, p in keys.items():
        report[name] = list(map(int, p))
        print(name, len(p))
        if len(p):
            output(out / name, X[p])
    report["digests"] = {
        f.name: sha(f.read_bytes())
        for f in out.glob("*.points")
        if f.name.split(".")[0] in (*keys, "live")
    }
    (out / "roster.json").write_bytes(encode(report))


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__)
    for t in ("old", "out", "anchor"):
        a.add_argument(t, type=Path)
    p = a.parse_args()
    build(p.old, p.out, p.anchor)
