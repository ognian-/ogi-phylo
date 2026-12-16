"""Does dispersion across shared donors tell us where conditioning pays?"""

import argparse
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table
from next_fresh import CASES
from survive_predict import ALL, read_rows

METHODS = ("trajectory", "direct", "raw", "spectral", "shuffle", "quartet")
LOCK = "e5fac18066fc2f16bddf84db208889c9a485f074c152e4d4165fcf7bc5c623d8"


def complement(prices, weights, first):
    # We charge two distinct actions even if no further gain is expected.
    average = np.round(weights @ prices / weights.sum(), 8)
    average[first] = np.inf
    return average.argmin()


def information(weights, path, truth, first):
    """Value in expected and realized points, holding the first call fixed."""
    prices = np.minimum(path[:, [first], -1], path[:, :, -1])
    fixed = complement(prices, weights, first)
    prefix = path[:, first, :3]
    _, ids = np.unique(prefix, axis=0, return_inverse=True)
    conditional = np.full(len(weights), -1)
    for cell in np.unique(ids):
        mask = ids == cell
        conditional[mask] = complement(prices[mask], weights[mask], first)
    gain = prices[:, fixed] - prices[np.arange(len(weights)), conditional]
    expected = weights @ gain / weights.sum()
    require(expected >= -1.1e-8, "negative expected information value")
    actual = (prefix == truth[first, :3]).all(axis=1)
    branches = np.unique(conditional[actual])
    require(len(branches) == 1, "prefix outside forecast support")
    y = truth[:, -1]
    return (
        max(0, round(expected, 8)),
        min(y[first], y[fixed]),
        min(y[first], y[branches[0]]),
    )


def change(y):
    delta = y[..., 2] - y[..., -1]
    return delta[..., :-1] - delta[..., [-1]]


def dispersion(w, path, truth):
    delta = change(path)
    mean = w @ delta
    return w @ ((delta - mean) ** 2), (change(truth) - mean) ** 2


def largest(x):
    return np.argsort(-np.round(x, 8), kind="stable")[:3]


def run(q, check):
    q = q / "confirm"
    require(digest(q / "uncertainty-plan.md") == LOCK, "changed study plan")
    frozen = q / "paid/freeze.json"
    panel = q / "schedule/producer"
    require(read(panel / "start.json")[str(frozen)] == digest(frozen), "wrong lock")
    files = read(frozen)["files"]
    store = {}
    for name in ("prices.npz", "quartet/prices.npz"):
        path = q / "paid" / name
        require(files[name] == digest(path), "changed predictions")
        with np.load(path) as arrays:
            store.update(arrays)
    rows = read_rows(panel / "actions/held.tsv")
    columns = ["arrival", "search1", "search2", "search3", "search4"]
    actual = {
        (r["case"], r["candidate_id"]): [int(r[k]) for k in columns] for r in rows
    }
    require(len(rows) == len(actual) == len(CASES) * len(ALL), "panel incomplete")
    results = []
    for i, case in enumerate(CASES):
        y = np.array([actual[case, a] for a in ALL])
        w = store["weights"][i]
        require(np.all(w > 0) and np.isclose(w.sum(), 1), "invalid donor weights")
        _, control = dispersion(w, store["direct_path"][i], y)
        for key in METHODS:
            path = store[key + "_path"][i]
            var, err = dispersion(w, path, y)
            stats = [information(w, path, y, a) for a in range(len(ALL))]
            expected, fixed, cond = np.array(stats).T
            results.append(
                {
                    "case": case,
                    "method": key,
                    "fixed": int(fixed.sum()),
                    "conditional": int(cond.sum()),
                    "expected": expected.sum(),
                    "gain": int((fixed - cond).sum()),
                    "selected_gain": int((fixed - cond)[largest(expected)].sum()),
                    "variance": var.mean(),
                    "mse": err.mean(),
                    "direct_mse": control[largest(var)].mean(),
                }
            )

    def summary(k):
        panel = [r for r in results if r["method"] == k]
        return {
            "method": k,
            **{
                name: round(float(np.mean([r[name] for r in panel])) / scale, 8)
                for name, scale in (
                    ("expected", 12),
                    ("gain", 12),
                    ("selected_gain", 3),
                    ("variance", 1),
                    ("mse", 1),
                    ("direct_mse", 1),
                )
            },
        }

    for name, rows in (("founders", results), ("report", list(map(summary, METHODS)))):
        path = q / f"uncertainty-{name}.tsv"
        table(path, rows, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
