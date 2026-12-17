"""Exploratory conversion from signed rigid deficits to objective gain forecasts."""

import argparse
import time
from pathlib import Path

import numpy as np
from foundry_face import Game
from foundry_signal import EPS, QUOTA, order, sketch
from foundry_signal_grade import publish
from scipy.sparse import eye
from scipy.sparse.linalg import splu


def values(game, mass, pool):
    """Project replacement prices onto the paid row span. Numerical predictor only."""
    a, c, b = game.a, game.c, game.b
    slack = c - a.T @ mass
    free = slack < 1e-7
    paid = np.flatnonzero(mass > EPS)
    raw = a[paid]
    d = a[pool].multiply((1 / game.scale[pool])[:, None]).tocsr()
    length = np.maximum(1e-10, np.sqrt(raw[:, free].power(2).sum(axis=1).A.ravel()))
    scaled = raw.multiply((1 / length)[:, None]).tocsr()
    g = scaled[:, free]
    h = splu((g @ g.T + 1e-11 * eye(len(paid))).tocsc())
    target = d[:, free]
    u = h.solve((g @ target.T).toarray())
    # One refinement step for numerically nearly dependent paid rows.
    u += h.solve((g @ target.T).toarray() - g @ (g.T @ u))
    residual = d.T.toarray() - scaled.T @ u
    inverse = np.maximum(1, (u / (mass[paid] * length)[:, None]).max(axis=0))
    inverse = np.maximum(
        inverse, (residual[~free] / slack[~free, None]).max(axis=0, initial=0)
    )
    cost = residual[free & (c > 0)].max(axis=0, initial=0)
    aux = residual[free & (c == 0)].max(axis=0, initial=0)
    unit = b[pool] / game.scale[pool] - (b[paid] / length) @ u
    return np.where(
        aux <= 1e-8, np.maximum(0, (unit - cost * (b @ mass)) / (inverse + cost)), 0
    )


def proposals(game, active, mass, x, prior):
    s = (game.b - game.bank.rows @ x) / game.scale
    eligible = np.setdiff1d(game.ids, active)
    hist = order(eligible, np.maximum(np.column_stack([*prior, s]), 0).sum(axis=1))
    paid = np.flatnonzero(mass > EPS)
    cost = (np.arange(game.bank.columns) < game.bank.sites).astype(float)
    free = cost - game.bank.rows.T @ mass < 1e-7
    d = game.bank.rows.multiply((1 / game.scale)[:, None]).tocsr()
    norm = np.linalg.norm(sketch(d, paid, free), axis=1)
    contact = order(eligible, s / (norm + 1e-4))
    pool = np.array(list(dict.fromkeys([*contact[:128], *hist[:64]])), int)
    v = values(game, mass, pool)
    bids = pool[np.argsort(-v, kind="stable")]
    mix = list(dict.fromkeys([*bids[:8], *contact[:8], *hist[:QUOTA]]))
    return (
        {
            "contact": contact[:QUOTA],
            "history": hist[:QUOTA],
            "pivot": bids[:QUOTA],
            "blend": np.array(mix[:QUOTA]),
        },
        s,
        v,
    )


def run(root, case, check):
    src = root / "face" / case
    out = root / "signal" / case
    game = Game(src / "bank.txt")
    prior = []
    records = []
    for j in range(16 if case == "d10" else 8):
        with np.load(src / f"frame-{j:03}.npz") as f:
            active, mass, x = f["active"], f["mass"], f["x"]
            t = time.process_time()
            picks, s, v = proposals(game, active, mass, x, prior)
            cpu = time.process_time() - t
            prior.append(s)
            for name, ids in picks.items():
                t = time.process_time()
                gain = game.solve(np.union1d(active, ids))[0] - f["before"]
                records.append(
                    {
                        "case": case,
                        "frame": j,
                        "policy": name,
                        "gain": gain,
                        "ids": ",".join(map(str, ids)),
                        "positive": int((v > 1e-8).sum()),
                        "max_bid": v.max(),
                        "proposal_cpu": cpu,
                        "refit_cpu": time.process_time() - t,
                    }
                )
        print(
            case,
            j,
            round(cpu, 3),
            round(v.max(), 6),
            [round(float(r["gain"]), 5) for r in records[-4:]],
            flush=True,
        )
    publish(out / "value.tsv", records, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("cases", nargs="+", choices=("d3", "d4", "d10"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for case in args.cases:
        run(args.root, case, args.check)
