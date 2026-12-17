"""Exploratory direct transfer with size ordering alone and no scaffold metadata."""

import argparse
from pathlib import Path

from alternatives_signal import (
    Landscape,
    ft,
    neighbors,
    order,
    ordered,
    physical,
    read_rows,
    require,
    table,
    transfer,
    triplets,
)
from alternatives_signal_aligned import arrange
from alternatives_signal_oracle import rosters, summary


def evaluate(panel, r, seed, k):
    panel.g = Landscape(ft.data(f"literal-{seed}/{r['case']}"))
    panel.case = r["case"]
    panel.w, panel.price = ordered(Path(r["witness"]))
    panel.w = arrange(panel.w)
    panel.raw = list(map(arrange, physical(Path(r["snapshot"]) / "source.pb")))
    g = panel.g
    groups = []
    pulses, outside = triplets(panel.w, g, True)
    base = transfer(pulses, outside)
    for i, tree in enumerate(dict.fromkeys([panel.w, *panel.raw])):
        parent = g.score(tree)
        if parent > panel.price + 4:
            continue
        support, _ = triplets(tree, g)
        direct = transfer(support, outside)
        ranking = order(direct)
        moves = {
            j: (j, y, g.score(y))
            for j, y in enumerate(neighbors(tree))
            if not i or j in ranking[:k]
        }
        if not i:
            require(
                all(parent - value == base[j] for j, _, value in moves.values()),
                "incumbent",
            )
        groups.append((tree, parent, ranking, moves))
    rows = [(t, p, [moves[j] for j in sorted(moves)]) for t, p, _, moves in groups]
    return summary(panel, f"direct{k}", len(panel.raw), rows)


def run(root, check):
    from types import SimpleNamespace

    src = root / "signal"
    for label, seed, rows in rosters(root):
        data = [
            evaluate(SimpleNamespace(), r, seed, k) for r in rows for k in (1, 2, 4)
        ]
        file = src / ("direct-" + label + ".tsv")
        table(file, data, check=check or file.exists())
        baseline = {
            r["case"]: r
            for r in read_rows(src / ("native-" + label + ".tsv"))
            if r["method"] == "all4"
        }
        for k in [1, 2, 4]:
            z = [r for r in data if r["method"] == f"direct{k}"]
            print(
                label,
                k,
                *[sum(r[c] for r in z) for c in ("best", "moves", "novel")],
                sum(r["topology"] == baseline[r["case"]]["topology"] for r in z),
                flush=True,
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
