"""Audit whether hidden failures admit any linear separator on their color budgets."""

import json
import warnings
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from construct_records import require
from futures_growth_integer import check
from scipy.optimize import linprog
from stitches_growth_cuts import completions, words
from stitches_growth_grade import chunks
from stitches_growth_lift import spanning


def separate(graphs, limits):
    cuts = []
    provenance = []
    for k in range(120):
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected:")
            out = linprog(
                [0] * len(limits) + [-1],
                cuts or None,
                [0] * len(cuts) or None,
                bounds=[(0, 1)] * len(limits) + [(0, 100)],
                options={"threads": 1},
            )
        require(out.success, "LP")
        y, t = out.x[:-1], out.x[-1]
        if t < 1.0e-7:
            weight = -out.ineqlin.marginals
            for scale in range(1, 1001):
                ticks = np.rint(weight * scale).astype(int)
                if ticks.sum() == scale and (ticks @ np.array(cuts)[:, :-1] == 0).all():
                    return {
                        "mixture": [
                            (int(n), i, vec)
                            for n, (i, vec) in zip(ticks, provenance)
                            if n
                        ]
                    }
            raise ValueError("inexact balance")
        changed = False
        for i, g in enumerate(graphs):
            a = spanning(g, y)
            if (a - limits) @ y < t - 1.0e-8:
                cuts.append([*(limits - a), 1])
                provenance.append((i, a.tolist()))
                changed = True
        if changed:
            continue
        for scale in range(1, 101):
            levels = np.rint(y * scale).astype(int)
            gap = min(int((spanning(g, levels) - limits) @ levels) for g in graphs)
            if gap > 0:
                return {"levels": levels.tolist(), "gap": gap}
        raise ValueError("inexact support")
    raise ValueError("too many pivots")


def run(a):
    d = np.load(a.data)
    raw = np.ascontiguousarray(d["raw"], np.uint8)
    x = chunks(a.points)[:, :667]
    cost = np.ascontiguousarray(x + d["costs"], np.int32)
    ids = np.flatnonzero(d["h"] == 1)
    m = d["packed"][ids]
    tight = incidence([z[1 : 1 + z[0]] for z in m], 667) @ x.T - d["debit"][ids, None]
    m = m[(tight == 0).any(axis=1)]
    ids = ids[(tight == 0).any(axis=1)]
    del tight
    f = check(a.lib, raw, m, d["absolute"][ids], cost, 1)
    out = []
    for i in np.flatnonzero(f.any(axis=1)):
        s = m[i, 1 : 1 + m[i, 0]].tolist()
        g = completions(words(raw, s), len(s), 1)
        for limits in np.unique(cost[f[i] > 0][:, s], axis=0):
            people = np.flatnonzero((cost[:, s] == limits).all(axis=1)).tolist()
            claim = separate(g, limits)
            out.append(dict(sites=s, limits=limits.tolist(), ids=people, **claim))
            print(
                i,
                people,
                "mixture" if "mixture" in claim else max(claim["levels"]),
                flush=True,
            )
    a.out.write_text(json.dumps(out))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["data", "lib", "points", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
