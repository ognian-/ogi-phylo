"""Exploratory ablations on the frozen replay after inspecting the first results."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
import reach_records as rr
from scipy.stats import rankdata
from violation_grade import grade, summary
from violation_pilot import CASES, logdet


def top(scores, order, k):
    ranking = np.argsort(-np.round(scores[order], 10), kind="stable")
    return list(map(int, order[ranking[:k]]))


def tail(z, q, order, k, prefix):
    """Condition log determinant on the fixed prefix, then fill remaining slots."""
    unit = z / np.maximum(np.linalg.norm(z, axis=1, keepdims=True), 1e-10)
    scaled = q[:, None] * unit
    base = scaled[prefix]
    l = np.linalg.cholesky(np.eye(z.shape[1]) + base.T @ base)
    remaining = order[~np.isin(order, prefix)]
    y = np.linalg.solve(l, scaled[remaining].T).T
    ids = logdet(
        y, np.linalg.norm(y, axis=1), np.arange(len(remaining)), k - len(prefix)
    )
    return prefix + list(map(int, remaining[ids]))


def select(history, seed):
    """Only newly issued anchor outcomes from prior rounds enter here."""
    t = len(history)
    n = history[0].shape[0]
    k = (n + 3) // 4
    order = np.random.default_rng(seed + t).permutation(n)
    birth = np.stack([m[:, -1] for m in history], axis=1)
    f = np.zeros((n, t))
    for j, m in enumerate(history):
        f[:, : j + 1] += m
    exposure = np.arange(t, 0, -1)
    # Omit each row's own discovery point. Use only its response on
    # earlier assignments, divided by the remaining opportunities.
    retro = (f - birth) / np.maximum(exposure - 1, 1)
    f /= exposure
    value = f.sum(axis=1)
    p = top(value, order, k)
    prefix = p[: 3 * k // 4]
    q = 1 + rankdata(np.round(value, 10), method="average") / n
    x = f / np.maximum(np.linalg.norm(f, axis=0), 1e-10)
    u, s, _ = np.linalg.svd(x, full_matrices=False)
    z = u * (s / np.sqrt(s * s + (s[0] / 4) ** 2 + 1e-20))
    shuffled = z[np.random.default_rng(seed + t + 500).permutation(n)]
    return {
        "direct": p,
        "frequency": top((birth > 0).sum(axis=1), order, k),
        "birth": top(birth.sum(axis=1), order, k),
        "weighted_birth": top((birth / exposure).sum(axis=1), order, k),
        "earlier": top(retro.sum(axis=1), order, k),
        "tail": tail(z, q, order, k, prefix),
        "permuted": tail(shuffled, q, order, k, prefix),
    }


def build(q, case, src, dst):
    log = json.loads((src / f"{case}.json").read_bytes())
    prices = np.load(src / f"{case}.npy", allow_pickle=False)
    _, file, pin = CASES[case]
    rows = [
        (tuple(s), rhs) for s, rhs in json.loads(rr.read(q / "records" / file, pin))
    ]
    history = []
    offset = 0
    for t, step in enumerate(log["turns"]):
        if t >= 4:
            choices = select(history, log["seed"])
            rr.require(
                choices["direct"] == step["selected"]["history"], "history mismatch"
            )
            step["selected"] = choices
        cohort = dict(rows[offset : offset + step["added"]])
        block = np.zeros((step["anchors"], t + 1))
        for g, key in step["index"].items():
            b = cohort[tuple(key)]
            block[int(g)] = np.maximum(
                0, b - prices[: t + 1, key].sum(axis=1)
            ) / np.sqrt(len(key))
        history.append(block)
        offset += step["added"]
    (dst / f"{case}.json").write_bytes(rr.encode(log))
    np.save(dst / f"{case}.npy", prices)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("pilot", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--jobs", type=int, default=4)
    args = cli.parse_args()
    args.output.mkdir()
    with ProcessPoolExecutor(max_workers=args.jobs) as executor:
        for name in ("d2", "d8"):
            build(args.archive, name, args.pilot, args.output)
            plans = grade(name, args.archive, args.output, executor)
            result = summary(plans)
            prior = json.loads((args.pilot / f"{name}-grade.json").read_bytes())
            rr.require(
                all(
                    a["batches"]["direct"] == b["batches"]["history"]
                    for a, b in zip(plans, prior["plans"], strict=True)
                ),
                "replication",
            )
            print(name, json.dumps(result), flush=True)
            (args.output / f"{name}-grade.json").write_bytes(
                rr.encode({"plans": plans, "summary": result})
            )
