"""Exploratory rolling forecasts from the last published scores and producer counts."""

import argparse
from collections import defaultdict
from pathlib import Path
from statistics import mean

import numpy as np
from foundry_time import dmd
from foundry_time_factors import lift
from frontier_actions import read, require, table
from memory_shared import scores
from survive_predict import read_rows


def previous(panel):
    keys = []
    prices = []
    changes = []
    for c, r in sorted(panel.items()):
        for p, a in r["offers"].items():
            h = np.array(a["labels"]["early5"]["history"], float)
            keys.append((c, p))
            prices.append(r["before"] - h[:, 0])
            changes.append(np.column_stack([np.diff(h[:, 0]), h[1:, 6:]]))
    return keys, np.stack(prices), np.stack(changes)


def measured(u):
    prices = []
    changes = []
    keys = []
    jobs = defaultdict(list)
    for r in read_rows(u / "time/events.tsv"):
        jobs[r["case"], r["key"]].append(r)
    for row in read_rows(u / "time/chronicle.tsv"):
        key = row["case"], row["key"]
        keys.append(key)
        price = [int(row[k]) for k in ("price", "job2", "job4", "job6", "job8")]
        prices.append(price)
        data = np.array(
            [
                [int(r["gain"]), int(r["kind"] == "paths"), int(r["kind"] == "paid")]
                for r in jobs[key]
            ]
        )
        changes.append(data.reshape(4, 2, 3).sum(1))
        require(np.array_equal(-np.diff(price), changes[-1][:, 0]), "rolling gains")
    return keys, np.stack(prices), np.stack(changes)


def filtered(history):
    """Edges compare the last local rate per producer between consecutive pairs."""
    length = history.shape[1]
    d = np.diff(np.eye(length), axis=0)
    vals, vec = np.linalg.eigh(d.T @ d)
    smooth = (vec * np.exp(-vals)) @ vec.T
    z = np.einsum("ij,njk->nik", smooth, history)
    return np.hstack(
        (z[:, -1], history[:, -1] - z[:, -1], np.linalg.norm(z - history, axis=1))
    )


def posterior(train, prefix):
    """Train without any input from the future of a held row."""
    keys, _, series = train
    n = len(series)
    k = prefix.shape[1]
    require(0 < k < 4, "invalid prefix")
    context = np.vstack([series[:, :k], prefix])
    x = context[:, -1]
    heat = filtered(context)
    future = dmd(series, x)
    groups = np.array([i[0] for i in keys])
    y = series[:, k:, 0].sum(1)
    out = {"current": np.zeros(len(prefix))}
    for name, q in [
        ("latest", x),
        ("sequence", context.reshape(len(context), -1)),
        ("diffusion", np.hstack([x, heat])),
        ("dmd", np.hstack([x, future])),
    ]:
        out[name] = scores(q[:n], y, q[n:], groups=groups)
    all_features = np.hstack([x, heat, future])
    out["exact"] = lift(all_features, groups)(y)[n:]
    return {key: np.maximum(0, v) for key, v in out.items()}


def evaluate(source, target):
    keys, prices, gains = target
    groups = defaultdict(list)
    for i, k in enumerate(keys):
        groups[k[0]].append(i)
    for t in (1, 2, 3):
        projections = posterior(source, gains[:, :t])
        for method, save in projections.items():
            estimated = prices[:, t] - save
            for c, idx in sorted(groups.items()):
                selected = min(idx, key=lambda i, p=estimated: (p[i], keys[i][1]))
                err = estimated[idx] - prices[idx, 4]
                yield {
                    "case": c,
                    "jobs": 2 * t,
                    "method": method,
                    "regret": int(prices[selected, 4] - prices[idx, 4].min()),
                    "mse": float(np.mean(err**2)),
                    "centered": float(np.var(err)),
                    "reversed": int(
                        prices[selected, t] == prices[idx, t].min()
                        and prices[selected, 4] > prices[idx, 4].min()
                    ),
                }


def run(u, paid, check):
    root = u / "time"
    source = previous(read(root / ("prior.json" if paid else "memory.json")))
    target = measured(u) if paid else previous(read(root / "prior.json"))
    data = list(evaluate(source, target))
    grouped = defaultdict(list)
    for v in data:
        grouped[v["jobs"], v["method"]].append(v)
    summary = []
    for (n, m), rows in sorted(grouped.items()):
        summary.append(
            {
                "jobs": n,
                "method": m,
                "cases": len(rows),
                "regret": sum(r["regret"] for r in rows),
                "reversed": sum(r["reversed"] for r in rows),
                "rmse": mean(r["mse"] for r in rows) ** 0.5,
                "centered_rmse": mean(r["centered"] for r in rows) ** 0.5,
            }
        )
    label = "fresh" if paid else "transfer"
    for suffix, batch in (("rolling", data), ("rolling-summary", summary)):
        file = root / f"{label}-{suffix}.tsv"
        table(file, batch, check or file.exists())
    comparisons = []
    for jobs in (2, 4, 6):
        baseline = {r["case"]: r["regret"] for r in grouped[jobs, "dmd"]}
        for control in ("current", "latest"):
            delta = np.array(
                [r["regret"] - baseline[r["case"]] for r in grouped[jobs, control]]
            )
            idx = np.random.default_rng(7719320).integers(
                0, len(delta), (5000, len(delta))
            )
            lo, hi = np.percentile(delta[idx].sum(1), [2.5, 97.5])
            comparisons.append(
                {
                    "jobs": jobs,
                    "method": "dmd",
                    "control": control,
                    "saved": int(delta.sum()),
                    "wins": int(sum(delta > 0)),
                    "losses": int(sum(delta < 0)),
                    "lo": float(lo),
                    "hi": float(hi),
                }
            )
    table(root / (label + "-rolling-pairs.tsv"), comparisons, check)
    print(label, len(summary))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--paid", action="store_true")
    args = cli.parse_args()
    run(args.u.resolve(), args.paid, args.check)
