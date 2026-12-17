"""Reconcile local, distance and quartet evidence against the held d10 vectors."""

import json
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

import numpy as np

from repairs_signal import W, require, table
from reversals_signal_dp import read
from reversals_signal_panel import PREV, issue


def grade(root, check):
    f = root / "signal"
    r = root / "branch"
    ids = json.loads((r / "full.json").read_text())
    pay = np.vstack(
        [
            np.loadtxt(r / n, dtype=int, skiprows=1, ndmin=2)
            for n in ("full.points", "full.1.points")
        ]
    )
    observed = np.load(root.parent / W / "dual/base.npz")["raw"].max(1)
    variant = observed != 0
    lookup = {
        tuple((q[:667] + observed)[variant]): i
        for i, q in zip(ids["d4"], pay, strict=True)
    }
    require(len(lookup) == 124, "unique cohort")
    issue(root, True)
    targets = {"d2": list(range(55)), "d3": [52, 223, 229]}
    for key in ["d4", "new"]:
        targets[key] = [lookup[t] for t in read(f / (key + ".in"))[2]]
    require(sorted(targets["d4"] + targets["new"]) == ids["offline_survivors"], "D4")
    broad = []
    for name in ["d2", "d3", "d4", "new"]:
        summary = f / ("d3.trace.ok" if name == "d3" else name + ".trace")
        hist = [
            list(map(int, t.split()[:-1])) for t in summary.read_text().splitlines()
        ]
        require(len(hist) == len(targets[name]), "target count")
        counts = defaultdict(list)
        states = {}
        total = 0
        for line in (f / (name + ".labels")).read_text().splitlines():
            z = line.split()
            if z[0] == "level":
                i, k, *v = map(int, z[1:])
                require(sum(v) == hist[i][3 + k], "counts")
                states[i, k] = v
                total += v[3]
        require(
            sum(sum(h[3:]) for h in hist) == sum(map(sum, states.values())), "DP total"
        )
        for line in (f / (name + ".narrow")).read_text().splitlines():
            z = line.split()
            if z[0] == "paid":
                i, k, m, o, found = map(int, z[1:])
                require(not found, "candidate for verification")
                counts[i, k].append((m, o))
        require(z[0] == "done" and int(z[1]) == total and int(z[-1]) == 0, "coverage")
        print(name, len(hist), sum(sum(h[3:]) for h in hist), *z)
        for i, h in enumerate(hist):
            for k, n in enumerate(h[3:]):
                v = states.get((i, k), [0] * 4)
                p = counts[i, k]
                require(len(p) == v[-1], "open forests")
                broad.append(
                    {
                        "panel": name,
                        "id": targets[name][i],
                        "k": k,
                        "eligible": n,
                        "empty": v[0],
                        "outside": v[1],
                        "disconnected": v[2],
                        "connected": v[3],
                        "compared": sum(m for m, _ in p),
                        "allowed": sum(m for _, m in p),
                        "found": 0,
                    }
                )
    table(f / "forests.tsv", broad, check=check or (f / "forests.tsv").exists())
    previous = root.parent / PREV / "signal"
    direct = []
    for level, size in zip(range(629, 633), [9866, 40638, 77390, 113617], strict=True):
        tested = next(
            s
            for s in (f / f"d3-{level}.log").read_text().splitlines()
            if s.startswith("tested ")
        )
        n, _, all_moves, priced, qualified, hits, compared, reused, stopped = map(
            int, tested.split()[1:]
        )
        require(n == size and hits == 0, "screen")
        direct.append(
            {
                "first": level,
                "trees": n,
                "moves": all_moves,
                "pairs": priced,
                "legal": qualified,
                "compatible": hits,
                "probes": compared,
                "reused": reused,
                "stopped": stopped,
            }
        )
    table(f / "direct.tsv", direct, check=check or (f / "direct.tsv").exists())
    old = 107035869 + 28574757
    print(
        "direct count",
        sum(r["legal"] for r in direct),
        "exact 630",
        sum(r["legal"] for r in direct) - old,
    )
    require((previous / "d3rest-0.in").is_file(), "prior")


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    grade(a.archive.resolve(), a.check)
