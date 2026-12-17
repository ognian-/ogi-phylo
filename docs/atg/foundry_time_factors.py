"""Exploratory representation and decomposition controls on identical paid menus."""

import argparse
import time
from pathlib import Path

import numpy as np
from foundry_time import arrays, directed, dmd, geometry
from foundry_time_grade import grade, historical
from foundry_time_history import blinding, split
from frontier_actions import read, table
from memory_shared import _normalized, _weights, scores
from survive_predict import read_rows


def exact_pairs(x, y):
    """Expected Gram of the 24 random off-diagonal probes."""
    d = x.shape[1]
    if d < 2:
        return np.zeros((len(x), len(y)))
    return 24 * ((x @ y.T) ** 2 - (x * x) @ (y * y).T) / (d * (d - 1))


def dual(k, y, w, width):
    """Centered weighted kernel ridge. The intercept is free."""
    n = len(w)
    r = k @ w
    centered = k - r[:, None] - r[None, :n] + w @ r[:n]
    sw = np.sqrt(w)
    gram = sw[:, None] * centered[:n] * sw
    ridge = max(1e-10, 0.1 * gram.trace() / width)
    mu = w @ y
    beta = np.linalg.solve(gram + ridge * np.eye(n), sw * (y - mu))
    return mu + centered @ (sw * beta)


def lift(x, groups):
    n = len(groups)
    w, _ = _weights(n, None, groups)
    centered = x - w @ x[:n]
    sigma = np.sqrt(w @ (centered[:n] ** 2))
    z = np.clip(centered / np.where(sigma > 1e-10, sigma, 1.0), -8.0, 8.0)
    z[:, sigma <= 1e-10] = 0
    inc = _normalized(x, z, n, w)
    kernel = inc @ inc[:n].T + exact_pairs(z, z[:n])
    return lambda y: dual(kernel, y, w, inc.shape[1] + 24)


def only_time(panel):
    blocks = []
    for _, r in sorted(panel.items()):
        batch = [{**a, "new": [], "strict": []} for _, a in sorted(r["offers"].items())]
        if batch:
            blocks.append(geometry(batch))
    return np.vstack(blocks)


def sweep(training, held):
    clock = "early5"
    train, items, x, geo, z = arrays(training)
    test, data, h, local, current = arrays(held)
    groups = np.array([k[0] for k in train])
    n = len(groups)
    labels = [i["labels"][clock] for i in items]
    hist = np.array([r["history"] for r in labels], float)
    y = np.array([r["target"][0] for r in labels], float)
    ordinary = np.mean([r["target"][-1] for r in labels])
    base = np.vstack([x, h])
    t = np.vstack([z, current])
    time_only = np.vstack([only_time(training), only_time(held)])
    cellular = np.vstack([geo, local])
    evolution = dmd(hist, t)
    transitions = directed(hist, t)
    representations = {
        "raw": base,
        "chain": np.hstack([base, time_only]),
        "sheaf": np.hstack([base, cellular]),
        "transfer": np.hstack([base, transitions]),
        "dmd": np.hstack([base, evolution]),
        "all": np.hstack([base, cellular, evolution, transitions]),
    }
    for name, q in representations.items():
        fit = lambda mode, a=y, q=q: scores(q[:n], a, q, mode=mode, groups=groups)
        direct = fit("direct")
        err = y - direct[:n]
        shuffle = err.copy()
        rng = np.random.default_rng(7719320)
        for c in np.unique(groups):
            idx = np.flatnonzero(groups == c)
            shuffle[idx] = err[rng.permutation(idx)]
        exact = lift(q, groups)
        predictions = {
            "direct": direct,
            "normalized": fit("normalized"),
            "sketch": fit("spectral"),
            "exact": exact(y),
            "residual": direct + fit("spectral", err),
            "residual-exact": direct + exact(err),
            "shuffle-exact": direct + exact(shuffle),
        }
        for family, values in predictions.items():
            for (c, p), item, v in zip(test, data, values[n:], strict=True):
                yield {
                    "case": c,
                    "parent": p,
                    "schedule": clock,
                    "method": f"{name}/{family}",
                    "gain": round(float(v), 7),
                    "score": round(float(item["before"] - ordinary - v), 7),
                }


def run(u, check, paid):
    tic = time.process_time()
    root = u / "time"
    if paid:
        rows = read_rows(root / "responses.tsv")
        for r in rows:
            for k in ("gain", "cap_gain", "price", "score", "work"):
                r[k] = float(r[k])
        grade(
            root,
            "factors-fresh",
            read_rows(root / "factor-predictions.tsv"),
            rows,
            check,
        )
    else:
        active = read(root / "prior.json")
        memory = read(root / "memory.json")
        fresh = read(root / "fresh.json")
        table(root / "factor-predictions.tsv", list(sweep(active, fresh)), check)
        answers = historical(u)
        grade(
            root,
            "factors-transfer",
            list(sweep(memory, blinding(active))),
            answers,
            check,
        )
        matched = []
        for i in range(8):
            train, held = split(active, i)
            matched.extend(sweep(train, blinding(held)))
        grade(root, "factors-warm", matched, answers, check)
    print("seconds", round(time.process_time() - tic, 4))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--paid", action="store_true")
    args = cli.parse_args()
    run(args.u.resolve(), args.check, args.paid)
