"""Refine unresolved branches in a price-conditioned mutation hierarchy."""

import json
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run

import numpy as np
from cursors_signal_native import encode
from horizons_signal_backbone import hierarchy
from horizons_signal_closure import kernel, price
from repairs_signal import digest, forest, require
from stitches_signal import PREVIOUS
from stitches_signal_check import counter


def refinements(root, clades, raw, count, seed):
    n = len(raw[0])
    tree = hierarchy(clades, n)
    index = {1 << i: i for i in range(1, n)}
    lines = [f"{n} {len(raw)} {len(tree)} {seed} {count}"]
    lines.extend(" ".join(map(str, t)) for t in raw.T)
    for i, (v, ch) in enumerate(tree.items(), n):
        index[v] = i
        lines.append(" ".join(map(str, [len(ch)] + [index[c] for c in ch])))
    text = "\n".join(lines) + "\n"
    paid = run(
        [root / "refine"], input=text, capture_output=True, check=True, text=True
    )
    records = [list(map(int, l.split())) for l in paid.stdout.splitlines()]
    require(len(records) == count, "refinement count")
    return records


def rated(root, idx, count, check=False):
    a = root / "signal"
    g = forest(root.parent / PREVIOUS, "d10", True)
    vector = counter(g)
    values = np.loadtxt(a / f"{idx}.in", dtype=int)
    raw = values[:, -298:]
    caps = values[:, 0]
    active = list(g.active)
    assert np.all(
        np.array([1 if len(set(r)) > 1 else 0 for r in raw])
        == np.isin(range(len(raw)), active)
    )
    raw = raw[active]
    menus = json.loads((a / f"{idx}.menus.json").read_text())
    result = json.loads((a / f"{idx}.sol.json").read_text())
    anchors = {
        "forced": {
            s
            for M in menus.values()
            if M
            for s in set.intersection(*map(set, M))
            if s.bit_count() > 1
        }
    }
    if result.get("solution"):
        anchors["menu"] = {
            s for M in result["solution"].values() for s in M if s.bit_count() > 1
        }
    proposals = []
    for arm, clades in anchors.items():
        low = price(kernel(a / "soft.so"), hierarchy(clades, g.n + 1), raw)
        allruns = refinements(a, clades, raw, count, 712107)
        best = None
        for serial, row in enumerate(allruns):
            score, *values = row
            nodes = [None] + list(range(g.n))
            for u, v in zip(values[::2], values[1::2], strict=True):
                require(
                    u > 0 and v > 0 and not (g.tax[nodes[u]] & g.tax[nodes[v]]), "tree"
                )
                nodes.append(g.combine(nodes[u], nodes[v]))
            t = nodes[-1]
            fees = vector(t)
            require(
                g.tax[t] == (1 << g.n) - 1
                and g.score(t) == score == int(fees.sum())
                and np.all(fees >= low),
                "reference included",
            )
            missed = int(np.maximum(fees - caps[active], 0).sum())
            novel = int(np.maximum(fees - vector(g.witness), 0).sum())
            proposals.append(
                {
                    "arm": arm,
                    "serial": serial,
                    "score": score,
                    "missed": missed,
                    "novel": novel,
                }
            )
            if best is None or (score, missed, serial) < best[:3]:
                best = (score, missed, serial, t)
        score, missed, serial, t = best
        output = a / f"{idx}-{arm}.pb"
        value, _ua = encode(g, t, output, check)
        require(value == score, "literal")
        print(
            idx,
            arm,
            len(clades),
            int(low.sum()),
            allruns[0][0],
            score,
            missed,
            serial,
            digest(output),
            flush=True,
        )
    (a / f"{idx}.physical.json").write_text(json.dumps(proposals))


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("ids", nargs="+", type=str)
    cli.add_argument("--count", type=int, default=8)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    for i in a.ids:
        rated(a.root, i, a.count, a.check)
