"""Issue d10 assignments retained after the prior stage and its first 18 discharges."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np

from futures_signal_panel import PREVIOUS, D
from repairs_signal import digest, forest, require, vectors
from stitches_signal import payload

REMOVED = {
    17,
    18,
    38,
    40,
    42,
    43,
    83,
    84,
    134,
    135,
    204,
    206,
    207,
    208,
    215,
    216,
    225,
    226,
}
PREV = "atg-futures.nXwQj86H"


def all_panels(root, ids, panels, inputs):
    g = forest(root.parent / PREVIOUS, "d10", True)
    base, minimum, _, _ = vectors(g, root.parent / D / "branch")
    active = np.array(list(g.active))
    q = []
    for f, h in panels:
        require(digest(inputs / f) == h, "panel changed")
        q.extend(np.loadtxt(inputs / f, skiprows=1, usecols=active, ndmin=2, dtype=int))
    prices = np.array(q)[ids] + minimum
    require(np.all(prices.sum(1) == 628), "price")
    require(np.all(np.maximum(prices - base, 0).sum(1) == 4), "distance")
    return payload(g, prices, 1, 3, 565903, 632, 0, 1)


def issue(root, check):
    history = root.parent / PREV / "branch"
    labels = json.loads((history / "grade.json").read_text())["d4"]
    ids = sorted(set(labels) - REMOVED)
    require(len(ids) == 103, "historical")
    p = json.loads((history / "d4.json").read_text())["panels"]
    text = all_panels(root, ids, p, history)
    fresh = all_panels(
        root,
        [0, 1, 2],
        [
            (
                "fullnew.points",
                "46b00d0b4f28f8c7024c88ac19baa50a048a464803dad2e9d92df1b2c54f3a3b",
            )
        ],
        root / "branch",
    )
    for name, value in [
        ("d4.in", text),
        ("d4.ids", json.dumps(ids) + "\n"),
        ("new.in", fresh),
    ]:
        path = root / "signal" / name
        if check or path.exists():
            require(path.read_text() == value, "issued manifest mismatch")
        else:
            path.write_text(value)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    issue(a.archive.resolve(), a.check)
