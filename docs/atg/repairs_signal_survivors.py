"""Rescore the 60 post-discovery d10 targets against the fixed one-step frontier."""

from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

import numpy as np
from repairs_signal import D, digest, forest, require, table, vectors


def measure(root, check):
    folder = root / "signal"
    g = forest(root, "d10", True)
    base, minimum, old, _ = vectors(g, root.parent / D / "branch")
    idx = np.array(list(g.active))
    c = np.zeros(667, dtype=int)
    m = np.zeros(667, dtype=int)
    c[idx] = base
    m[idx] = minimum
    path = folder / "site629.tsv"
    table(
        path,
        [
            {"site": i + 1, "minimum": m[i], "cost": c[i], "excess": c[i] - m[i]}
            for i in range(len(c))
        ],
        check=check or path.exists(),
    )
    text = " ".join(map(str, c - m)) + "\n"
    path = folder / "site629.txt"
    if path.exists() or check:
        require(path.read_text() == text, "629 excess")
    else:
        path.write_text(text)
    print(
        "site629",
        digest(path),
        "cost",
        c[[371, 410]],
        "excess",
        (c - m)[[371, 410]],
        flush=True,
    )
    file = root / "branch/last.points"
    targets = np.loadtxt(file, dtype=int, skiprows=1, ndmin=2)[:, :667] + m
    oldset = set(map(tuple, old.tolist()))
    prior = np.array([tuple(t[idx]) in oldset for t in targets])
    require(
        len(targets) == 60 and prior.sum() == 12 and np.all(targets.sum(1) == 628),
        "last points",
    )
    print("last", digest(file))
    lines = (folder / "front.log").read_text().splitlines()
    step = np.zeros((len(lines) - 1, 667), dtype=int)
    for i, line in enumerate(lines[1:]):
        _many, *delta = map(int, line.split())
        for p in delta:
            step[i, idx[abs(p) - 1]] = np.sign(p)
    prices = 629 + step.sum(1)
    diff = targets - c
    new = np.vstack([np.maximum(step - r, 0).sum(1) for r in diff])
    excess = np.maximum(-diff, 0).sum(1)
    out = []
    for i, t in enumerate(targets):
        out.append(
            {
                "id": i,
                "prior": int(prior[i]),
                "start": excess[i],
                "d372": diff[i, 371],
                "d411": diff[i, 410],
                **{f"e{p}": new[i, prices == p].min() for p in [629, 630, 631]},
            }
        )
    path = folder / "last.tsv"
    table(path, out, check=check or path.exists())
    for name, group in [
        ("prior", prior),
        ("fresh", ~prior),
        ("combined", np.ones(len(prior), bool)),
    ]:
        print(name, len(diff[group]), "distances", Counter(excess[group].tolist()))
        print(
            "increases",
            np.flatnonzero(diff[group].min(0) > 0) + 1,
            "decreases",
            np.flatnonzero(diff[group].max(0) < 0) + 1,
        )
        print("d372/411", Counter(map(tuple, diff[group][:, [371, 410]].tolist())))
        for p in [629, 630, 631]:
            best = new[group][:, prices == p].min(1)
            print(p, Counter(best.tolist()), sum(best < excess[group]))


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    measure(args.archive.resolve(), args.check)
