"""Independently verify all 198 forced path separations on exact d10 supports."""

import json
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path

import numpy as np

from reach_records import columns, data
from repairs_signal import W, digest, require
from reversals_signal_panel import PREV
from reversals_signal_quartet import QUADS


def joins(a, b, c, d):
    return tuple(sorted((tuple(sorted((a, b))), tuple(sorted((c, d))))))


def recorded(history, raw):
    rows = {}
    for sub in ["split/final", "branch/fiberproof", "branch/fiberproof2"]:
        directory = history / sub
        log = json.loads((directory / "replay.json").read_text())
        require(
            log["receipt"]["accepted"] == "1"
            and log["receipt"]["status"] == "verified",
            "receipt",
        )
        require(digest(directory / "proof.txt") == log["proof"], "replay bytes")
        require(
            np.array_equal(columns(*data(directory / "source.pb")), raw),
            "observation order",
        )
        d = {}
        with (directory / "proof.txt").open() as stream:
            for line in stream:
                if not line.startswith(
                    (
                        "topology_certify_weight_row S ",
                        "topology_certify_weight_site S ",
                    )
                ):
                    continue
                op, _, *fields = line.split()
                v = {k: int(n) for k, n in (s.split("=") for s in fields)}
                if op.endswith("_row"):
                    if v["kind"] == 0 and v["denominator"] == 1:
                        d[v["ordinal"]] = (v["count"], v["numerator"], [])
                elif v["row"] in d and v["numerator"] == v["denominator"]:
                    d[v["row"]][2].append(v["site"] - 1)
        for n, rhs, k in d.values():
            if 1 < n <= 32 and n == len(k) and k == sorted(set(k)):
                q = tuple(k)
                rows[q] = max(rows.get(q, rhs), rhs)
    return rows


def verify(root):
    dual = root / "dual"
    raw = np.load(root.parent / W / "dual/base.npz")["raw"]
    x = np.loadtxt(dual / "t.points", skiprows=1, dtype=int)[:, :667]
    rows = {tuple(q): v for q, v in json.loads((dual / "premises").read_text())}
    old = root.parent / PREV
    require(rows == recorded(old, raw), "premise extraction")
    panels = json.loads((old / "branch/d3.json").read_text())["panels"]
    targets = []
    for name, h in panels:
        filename = old / "branch" / name
        require(digest(filename) == h, "E3 panel")
        targets.extend(np.loadtxt(filename, skiprows=1, dtype=int, ndmin=2))
    require(
        np.array_equal(np.array(targets)[[52, 223, 229], :667], x),
        "assignment coordinates",
    )
    extras = json.loads((root / "signal/links.json").read_text())
    for i, quads in enumerate(QUADS):
        d = json.loads((dual / f"proof{i}.json").read_text())
        s = d["j"]
        cost = x[i] + raw.max(1)
        require(cost.sum() == 628 and s == 542 and cost[s] == 11, "demand")
        pairs = d["pairs"]
        require(
            len(pairs) == 12 and len({a for q in pairs for a in q}) == 24, "packing"
        )
        require(all(raw[s, a] != raw[s, b] for a, b in pairs), "required edge")
        expected = {joins(*q, *r) for q, r in combinations(pairs, 2)}
        got = set()
        used = set()

        def valid(k, i=i, used=used):
            q = tuple(k)
            require(
                q == tuple(sorted(set(k)))
                and len(k) > 0
                and 0 <= k[0] <= k[-1] < len(raw),
                "support",
            )
            require(x[i, k].sum() == (0 if len(k) == 1 else rows[q]), "tight")
            used.add(q)

        def confirm(a, b, steps, got=got):
            u = steps[0][0]
            prev = u
            for y, k, z in steps:
                require(y == prev, "broken chain")
                valid(k)
                require(np.array_equal(raw[k, a], raw[k, b]), "left")
                require(np.array_equal(raw[k, y], raw[k, z]), "right")
                require(not np.array_equal(raw[k, y], raw[k, a]), "different words")
                prev = z
            got.add(joins(a, b, u, prev))

        for a, b, steps in d["steps"]:
            confirm(a, b, steps)
        require(len(got) == len(d["steps"]) == 66 - len(quads), "word-only count")

        def check_path(path, site):
            t = path[0][0]
            for a, k, b in path:
                valid(k)
                require(
                    site in k and a == t and np.array_equal(raw[k, a], raw[k, b]),
                    "letter path",
                )
                t = b
            return path[0][0], t

        for q, (a, b, c, t) in enumerate(quads):
            y = c
            for extra in [z for z in extras if z["target"] == i][
                q : (q + 1) if i else 2
            ]:
                h = extra["site"]
                l, r = check_path(extra["left"], h)
                u, v = check_path(extra["right"], h)
                require(
                    (l, r, u) == (a, b, y) and raw[h, a] != raw[h, u],
                    "letter contradiction",
                )
                y = v
            require(y == t, "missing implication")
            got.add(joins(a, b, c, t))
        require(got == expected, "packing completeness")
        print(
            i,
            "site",
            s + 1,
            "cost",
            cost[s],
            "lower",
            len(pairs),
            "pairs",
            len(got),
            "supports",
            len(used),
            flush=True,
        )


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    verify(cli.parse_args().archive.resolve())
