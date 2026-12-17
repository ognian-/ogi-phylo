"""Exploratory exact products of empirical marginals on the frozen neighbors."""

import argparse
from pathlib import Path

import numpy as np
from bundles_clock import features, group, neighbors, standardized
from bundles_clock_marginal import contrast
from frontier_actions import read, require, table
from survive_predict import read_rows


def distribution(q, w, gap, room):
    """Preserve gains as random variables, moving either the gains or the second branch."""
    a, b, g, h = q
    left = np.repeat(np.arange(len(w)), len(w))
    right = np.tile(np.arange(len(w)), len(w))
    ww = w[left] * w[right]
    net = contrast(*q, gap, room)[0]
    split = contrast(a[left], b[left], g[right], h[right], gap, room)[0]
    independent = contrast(a[left], b[right], g[left], h[right], gap, room)[0]
    return {
        "joint": float(net @ w),
        "work_gain": float(split @ ww),
        "branches": float(independent @ ww),
    }


def calculate(root):
    train = read(root / "prior.json")
    fresh = read_rows(root / "features.tsv")
    for x in fresh:
        for k in (
            "j1",
            "j2",
            "work",
            "verify_work",
            "producer_work",
            "chart_work",
            "score",
            "nodes",
            "edges",
            "strict",
            "sum_gain",
            "max_gain",
            "paths",
            "paid",
        ):
            x[k] = int(x[k])
    n = len(train)
    z = standardized(np.array([features(x) for x in train + fresh], float), n)
    histories = group(train)
    indexes = {(r["case"], r["arm"]): k for k, r in enumerate(fresh)}
    pairs = np.array(
        [
            (a, b)
            for seq in histories.values()
            for pos, a in enumerate(seq)
            for b in seq[pos + 1 :]
        ]
    )
    diffs = np.array([train[b]["score"] - train[a]["score"] for a, b in pairs], float)
    work = np.array([x["labels"]["work"] for x in train], float)
    gain = np.array([x["labels"]["gain"] for x in train], float)
    rows = []
    for r in read_rows(root / "races.tsv"):
        c, p = r["case"], r["parent"]
        limit = r["cap"]
        if limit == "64":
            continue
        i, j = indexes[c, r["incumbent"]], indexes[c, p]
        gap = int(r["gap"])
        left = np.mean((z[pairs[:, 0]] - z[n + i]) ** 2, axis=1)
        right = np.mean((z[pairs[:, 1]] - z[n + j]) ** 2, axis=1)
        nearest, w = neighbors(
            left + right + 0.4 * (np.log1p(gap) - np.log1p(diffs)) ** 2
        )
        a, b = pairs[nearest].T
        room = np.inf if limit == "full" else int(limit) * 1e6 - int(r["bill"])
        est = distribution((work[a], work[b], gain[a], gain[b]), w, gap, room)
        require(abs(est["joint"] - float(r["hat_net"])) < 1e-10, "mismatched forecast")
        if limit == "full":
            require(abs(est["joint"] - est["work_gain"]) < 1e-10, "unlimited identity")
        rows.append(
            {
                "case": c,
                "parent": p,
                "gap": gap,
                "cap": limit,
                "truth": int(r["net"]),
                "plug_in": float(r["hat_mean"]),
                **est,
            }
        )
    for k in ("joint", "plug_in", "work_gain", "branches"):
        for cap in ("128", "256", "512", "full"):
            batch = [r for r in rows if r["cap"] == cap]
            actual = np.array([r["truth"] for r in batch]).reshape(64, 3)
            fit = np.array([r[k] for r in batch]).reshape(64, 3)
            err = fit - actual
            chosen = 0
            for founder in range(64):
                group_rows = batch[3 * founder : 3 * founder + 3]
                require(len({x["case"] for x in group_rows}) == 1, "founder order")
                chosen += min(
                    group_rows, key=lambda r, k=k: (-r[k], r["gap"], r["parent"])
                )["truth"]
            yield {
                "cap": cap,
                "method": k,
                "forecast": float(fit.mean()),
                "actual": float(actual.mean()),
                "mae": float(np.abs(err).mean()),
                "rmse": float(np.mean(err**2) ** 0.5),
                "centered_rmse": float(
                    np.mean((err - err.mean(1, keepdims=True)) ** 2) ** 0.5
                ),
                "selected": int(chosen),
            }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.r.resolve() / "clock"
    table(root / "independence.tsv", list(calculate(root)), args.check)
