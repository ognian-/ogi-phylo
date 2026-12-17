"""Price small products exactly under mandatory one-change binary splits."""

from argparse import ArgumentParser
from itertools import combinations
from math import prod
from pathlib import Path
from subprocess import run
from time import monotonic

import numpy as np
from stitches_signal import require, serialize, sets, table


def scaffold(data, dims, mandatory, idx):
    nested = {}
    for i in np.flatnonzero(mandatory & (dims == 2)):
        members = frozenset(np.flatnonzero(data[:, i] != data[0, i]).tolist())
        if len(members) > 1 and len(members) < len(data) - 1:
            nested.setdefault(members, int(idx[i]))
    nodes = sorted(nested, key=len) + [frozenset(range(len(data)))]
    kids = [[] for c in nodes]
    for i, c in enumerate(nodes[:-1]):
        p = next(j for j in range(i + 1, len(nodes)) if c < nodes[j])
        for z in kids[p]:
            require(c.isdisjoint(nodes[z]), "crossing forced splits")
        kids[p].append(i)
    labels = []
    for i, node in enumerate(nodes):
        here = set(node)
        for c in kids[i]:
            here -= nodes[c]
        labels.append(sorted(here))
    return list(nested.values()), kids, labels


def prepare(data, home, targets, index):
    dims = np.zeros(len(home), dtype=int)
    encoded = np.zeros_like(data)
    for i in range(len(home)):
        states, encoded[:, i] = np.unique(data[:, i], return_inverse=True)
        dims[i] = len(states)
    anchors, kids, labels = scaffold(encoded, dims, targets.max(0) == 1, index)
    text = [f"{len(data)} {len(home)} {len(labels)} {len(targets)}"]
    for i in range(len(index)):
        text.append(" ".join(map(str, [index[i], dims[i], home[i], *encoded[:, i]])))
    for c, l in zip(kids, labels, strict=True):
        text.append(" ".join(map(str, [len(c), len(l), *c, *l])))
    text.extend(" ".join(map(str, row)) for row in targets)
    return "\n".join(text) + "\n", dims, anchors


def execute(root, name, count, focus, check):
    g, cost, goals, _source = sets(root, name)
    ix = np.asarray(list(g.active)) + 1
    data = np.asarray(
        [
            list(map(int, p))
            for p in serialize(g, [g.witness], 1, 788039).splitlines()[1 : g.n + 2]
        ]
    )
    text, dims, anchors = prepare(data, cost, goals, ix)
    variable = np.flatnonzero(goals.max(0) > 1)
    changes = set(np.flatnonzero(goals.min(0) < cost))
    binary = [i for i in variable if dims[i] == 2]
    choices = binary if count >= 4 else variable
    sets_to_test = []
    for z in combinations(choices, count):
        if focus and len(changes.intersection(z)) < focus:
            continue
        if prod(dims[i] for i in z) > 16:
            continue
        sets_to_test.append(" ".join(map(str, [count, *z])))
    text += f"{len(sets_to_test)} 0\n" + "\n".join(sets_to_test) + "\n"
    path = root / "signal/conditional" / name
    path.mkdir(exist_ok=True, parents=True)
    tag = f"{count}-{focus}"
    print("start", tag, len(sets_to_test), "anchors", len(anchors), flush=True)
    before = monotonic()
    answer = run(
        [root / "signal/condition"],
        input=text,
        capture_output=True,
        text=True,
        check=True,
    )
    print(
        tag, answer.stderr.strip(), "wall", round(monotonic() - before, 3), flush=True
    )
    for file, value in [
        ("results", answer.stdout),
        ("counts", answer.stderr),
        ("anchors", " ".join(map(str, anchors)) + "\n"),
    ]:
        dest = path / f"{tag}.{file}"
        if check or dest.exists():
            require(dest.read_text() == value, "changed response")
        else:
            dest.write_text(value)
    lookup = {i: k for k, i in enumerate(ix)}
    killed = np.zeros(len(goals), dtype=bool)
    rows = []
    for line in answer.stdout.splitlines():
        paid, free, base, mn, *sites = map(int, line.split())
        coords = [lookup[i] for i in sites]
        price = goals[:, coords].sum(1)
        if paid > mn:
            block = price < paid
            killed |= block
            rows.append(
                {
                    "sites": ",".join(map(str, sites)),
                    "forced": paid,
                    "free": free,
                    "base": base,
                    "minimum": mn,
                    "cut": int(block.sum()),
                    "ids": ",".join(map(str, np.flatnonzero(block))),
                }
            )
    print("blocked", sum(killed), len(goals), "first", rows[:2], flush=True)
    if rows:
        path = path / f"{tag}.cuts.tsv"
        table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort")
    cli.add_argument("dimensions")
    cli.add_argument("focus", type=int)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    for cohort in a.cohort.split(","):
        for count in a.dimensions.split(","):
            execute(a.archive.resolve(), cohort, int(count), a.focus, a.check)
