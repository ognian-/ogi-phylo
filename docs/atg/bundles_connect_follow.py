"""Refit after every generation of recombined paid supports."""

import json
from time import monotonic

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from bundles_connect import start
from bundles_connect_fit import attach, close, publish, refit
from bundles_connect_grow import grow
from bundles_connect_moves import check
from foundry_parity import alias, combine


def resume(a, label):
    s = start(a)
    extras = json.loads((s.q / (label + ".json")).read_text())
    rows = [tuple(r) for r, _ in extras]
    oldrows = [k for k, _ in s.extras]
    wire.require(rows[: len(oldrows)] == oldrows, "foreign expansion")
    more = extras[len(s.extras) :]
    if more:
        s.append([tuple(r) for r, _ in more], np.array([v for _, v in more]))
    b = np.load(s.q / (label + ".npz"))["B"]
    wire.require(np.all(b >= s.B), "weakened parent")
    s.B = b
    s.cuts = json.loads((s.q / (label + "-round.json")).read_text())
    d = np.load(s.q / (label + "-round.npz"))
    s.x = d["x"]
    s.y = d["y"]
    s.act = d["active"]
    attach(s)
    wire.require(np.array_equal(s.B, d["B"]), "failed cut replay")
    return s


def truncate(s):
    s.A = s.A[: s.extent]
    s.B = s.B[: s.extent]


def extend(s, a):
    rng = np.random.default_rng(a.seed)
    if a.point:
        s.pt = banks.decode(a.point.read_bytes(), b"POINTS2")[0]
    known = set(s.keys.values())
    for k in range(a.rounds):
        t = monotonic()
        paid = [s.keys[i] for i in s.act[s.y > 1e-9] if i in s.keys]
        frac = [0.57, 0.79, 0.69, 0.89][k % 4]
        seeds = [
            tuple(
                sorted(
                    rng.choice(
                        row, max(1, int(len(row) * frac)), replace=False
                    ).tolist()
                )
            )
            for row in paid
        ]
        alpha = a.weight if k % 2 == 0 else 0.0
        values = grow(s, seeds, s.x, s.pt, alpha, rng, [0.6, 0.25, 0.35, 0.8][k % 4])
        keys = [key for key in values if key not in known]
        if not keys:
            continue
        keys.sort(key=lambda r: values[r][0] + alpha * values[r][1], reverse=True)
        for_check = keys[: a.keep]
        known.update(for_check)
        # Recheck both the LP point and the integer assignment. A current
        # uncovered LP violation is retained even after a point goes stale.
        rows = check(s, for_check, s.x, s.pt, (a.name, k))
        for r, v in alias(s, s.x).items():
            rows[r] = max(v, rows.get(r, 0))
        if not rows:
            continue
        tag = a.name + str(k)
        truncate(s)
        combine(s, rows)
        v = refit(s, tag, s.extent)
        print("stage", tag, v, len(rows), round(monotonic() - t, 2), flush=True)
        if v > 623.00001:
            break
    for j in range(a.parity):
        close(s, a.name + "-r" + str(j))
    v = s.bank.base + s.x[: s.bank.sites].sum()
    print("price", v, len(s.B), flush=True)
    if v > 623.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(v) + 1))


if __name__ == "__main__":
    from pathlib import Path

    cli = ap.args(__doc__)
    cli.add_argument("source")
    cli.add_argument("name")
    cli.add_argument("--seed", type=int, default=71)
    cli.add_argument("--rounds", type=int, default=8)
    cli.add_argument("--weight", type=float, default=0)
    cli.add_argument("--point", type=Path)
    cli.add_argument("--keep", type=int, default=1800)
    cli.add_argument("--parity", type=int, default=1)
    cli.add_argument("--publish", action="store_true")
    a = cli.parse_args()
    extend(resume(a, a.source), a)
