"""Minimum number of cuts needed to pay the positive-site deficits."""

import json
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from subprocess import run

import numpy as np
from cursors_signal import Forest
from cursors_signal_attach import serial
from horizons_signal_anchors import record
from horizons_signal_setup import IDS
from repairs_signal import forest, require
from stitches_signal import PREVIOUS


def issue(g, raw, vectors):
    v = record(g)
    n = len(raw[0])
    idx = np.flatnonzero((vectors < v).any(0))
    lines = [f"{n} {len(idx)} {len(vectors)}"]
    lines.extend(" ".join(map(str, row)) for row in raw[idx].T)
    edges = list(map(int, serial(g, g.witness).split()))
    lines.append(" ".join(map(str, [j + 1 for j in edges] + [2 * n - 3, 0])))
    lines.extend(" ".join(map(str, row)) for row in (v - vectors)[:, idx])
    return "\n".join(lines) + "\n"


def main(root, broad):
    d = root / "signal"
    anchors = [
        (r["name"], (root / r["witness"]).parent)
        for r in json.loads((d / "anchors.json").read_text())
        if r["score"] == 629
    ]
    ids = [
        *map(str, IDS),
        *[
            f"{tag}-{i}"
            for tag, count in [
                ("search", 4),
                ("exception", 1),
                ("other", 15),
                ("test", 64),
                ("e5", 64),
            ]
            for i in range(count)
        ],
    ]
    raw = np.loadtxt(d / "57.in", dtype=int)[:, -298:]
    vectors = np.array(
        [np.loadtxt(d / f"{idx}.in", dtype=int, usecols=[0]) for idx in ids]
    )
    if broad:
        from horizons_branch_roster import domain
        from horizons_signal_setup import BEFORE

        vectors = domain(root.parent / BEFORE / "branch")[:, :667] + np.array(
            [len(set(s)) - 1 for s in raw]
        )
        ids = list(range(len(vectors)))
    result = {}
    for name, p in [("original", None), *anchors]:
        g = forest(root.parent / PREVIOUS, "d10", True) if p is None else Forest(p)
        payload = issue(g, raw, vectors)
        out = run(
            [d / "radius"], input=payload, capture_output=True, check=True, text=True
        )
        data = [list(map(int, r.split())) for r in out.stdout.splitlines()]
        require(
            len(data) == len(ids) and all(j == i for i, (j, *_) in enumerate(data)),
            "radius rows",
        )
        print(name, Counter(r[2] for r in data), sum(r[3] for r in data), flush=True)
        result[name] = {idx: row[1:] for idx, row in zip(ids, data, strict=True)}
        (d / ("broad.json" if broad else "radius.json")).write_text(json.dumps(result))


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("--broad", action="store_true")
    a = cli.parse_args()
    main(a.root, a.broad)
