"""Use the active case d10 and force every variable target site into the first bit plane."""

import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np

from repairs_signal import D, digest, forest, require, vectors
from stitches_signal import PREVIOUS, payload

J = "atg-stitches.OhN7cZKH"
REMAINING = [52, 223, 229]


def cases(root, kind="d2", group=0):
    before = root.parent / PREVIOUS
    g = forest(before, "d10", True)
    base, minimum, _, _ = vectors(g, root.parent / D / "branch")
    active = np.array(list(g.active))
    family = "d3" if kind == "d3rest" else kind
    manifest = json.loads((root / "branch" / f"{family}.json").read_text())
    rows = []
    for f, h in manifest["panels"]:
        path = root / "branch" / f
        require(digest(path) == h, "panel changed")
        rows.extend(np.loadtxt(path, skiprows=1, usecols=active, ndmin=2, dtype=int))
    labels = np.array(rows) + minimum
    if kind == "d3rest":
        labels = labels[REMAINING]
        alt = root / "branch" / "bfiber.points"
        alternate = np.loadtxt(alt, skiprows=1, usecols=active, max_rows=3, dtype=int)
        require(np.array_equal(labels, alternate + minimum), "remaining panel labels")
    require(np.all(labels.sum(1) == 628), "price")
    selected = labels[group * 64 : group * 64 + 64]
    relevant = np.any(selected != base, axis=0)
    if relevant.sum() > 32:
        counts = (selected != base).sum(0)
        relevant[:] = False
        relevant[np.argsort(-counts, kind="stable")[:32]] = True
    order = np.argsort(~relevant, kind="stable")
    text = payload(g, selected[:, order], 1, 3, 565903, 632, 0, 1).splitlines()
    for i in range(1, g.n + 2):
        text[i] = "".join(text[i][s] for s in order)
    return (
        g,
        base,
        selected,
        active[order[: relevant.sum()]] + 1,
        "\n".join(text) + "\n",
    )


def issue(root, kind, group, check):
    _, _, q, sites, text = cases(root, kind, group)
    dest = root / "signal" / f"{kind}-{group}.in"
    if check or dest.exists():
        require(dest.read_text() == text, "input differs")
    else:
        dest.write_text(text)
    print(kind, group, len(q), len(sites), sites.tolist(), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("kind")
    cli.add_argument("group", type=int)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    issue(a.archive.resolve(), a.kind, a.group, a.check)
