"""Price a fresh menu under a temporal cellular sheaf and two forward models."""

import argparse
import time
from itertools import combinations
from pathlib import Path

import numpy as np
from foundry_time_data import CLOCKS, OLD
from frontier_actions import digest, read, require, table, write
from memory_shared import scores

METHODS = (
    "price",
    "direct",
    "sheaf",
    "dmd",
    "transfer",
    "normalized",
    "lift",
    "spectral",
    "shuffle",
    "hybrid",
)
FIELDS = (
    "gain",
    "p_win",
    "protect",
    "p_paths",
    "p_paid",
    "p_reply",
    "work",
    "ordinary_gain",
)


def incidence(actions):
    """Vertex 0 is shared. Each option contributes an introduction and a terminal."""
    n = 2 * len(actions) + 1
    # From local cost and gaps to a common cost interface.
    time_map = np.array([[1.0, 0, 0, 0], [1, 1, 0, 0], [1, 0, 1, 0], [0, 0, 0, 1]])
    maps = []

    def edge(i, j, restrict, weight):
        a = np.zeros((len(restrict), 4 * n))
        a[:, 4 * i : 4 * i + 4] = -restrict
        a[:, 4 * j : 4 * j + 4] = restrict
        maps.append(np.sqrt(weight) * a)

    for i in range(len(actions)):
        edge(0, 2 * i + 1, time_map, 1)
        edge(2 * i + 1, 2 * i + 2, time_map, 1)
    for i, j in combinations(range(len(actions)), 2):
        for key, rows in [("new", [1, 2]), ("strict", [0, 3])]:
            a, b = (set(actions[t][key]) for t in (i, j))
            if a & b:
                edge(2 * i + 2, 2 * j + 2, time_map[rows], len(a & b) / len(a | b))
    return np.vstack(maps)


def geometry(actions):
    b = incidence(actions)
    lap = b.T @ b
    vals, vec = np.linalg.eigh(lap)
    cells = np.array([item["cells"] for item in actions], float)
    require(np.all(cells[:, 0] == cells[0, 0]), "root mismatch")
    # Center b on the root independently in every block. Convert penalties to log cost.
    cells[:, :, :, 0] -= cells[0, 0, :, 0].copy()
    cells[:, :, :, 3] = np.log1p(cells[:, :, :, 3])
    stacked = np.concatenate([cells[:1, 0], cells[:, 1:].reshape(-1, 6, 4)])
    x = stacked.transpose(0, 2, 1).reshape(-1, 6)
    coeff = vec.T @ x

    def band(response):
        a = vec @ (response[:, None] * coeff)
        return a.reshape(-1, 4, 6)[1:].reshape(len(actions), 2, 4, 6)

    def summary(a):
        y = a[:, 1]
        return np.hstack(
            [y.mean(2), np.linalg.norm(y, axis=2), np.linalg.norm(y - a[:, 0], axis=2)]
        )

    heat = np.exp(-np.maximum(vals, 0))
    return np.hstack([summary(band(f)) for f in (heat, 1 - heat, vals * heat)])


def dmd(training, z):
    """Affine rank-six regularized DMD of seven state and access changes plus gain."""
    a = training[:, :-1].reshape(-1, z.shape[1])
    b = training[:, 1:].reshape(a.shape)
    center = a.mean(0)
    scale = np.maximum(a.std(0), 0.5)
    x = (a - center) / scale
    y = (b - b.mean(0)) / scale
    u, s, v = np.linalg.svd(x, full_matrices=False)
    rank = min(6, len(s))
    filt = s[:rank] / (s[:rank] ** 2 + 0.05 * max(s[0] ** 2, 1))
    op = (v[:rank].T * filt) @ (u[:, :rank].T @ y)
    p = z.copy()
    terms = []
    for _ in range(4):
        p = (np.clip((p - center) / scale, -5, 5) @ op) * scale + b.mean(0)
        terms.append(p)
    return np.hstack((terms[0], terms[-1], np.mean(terms, 0)))


def bins(a):
    # Current cumulative gain, survival and whether the last pair paid for paths.
    return (a[..., 0] >= 4).astype(int) + 2 * (a[..., 4] > 0) + 4 * (a[..., 6] > 0)


def directed(training, z):
    """A forward, time-inhomogeneous transfer on the eight marked states."""
    states = bins(training)
    p = np.eye(8)[bins(z)]
    terms = []
    for i in range(4):
        counts = np.ones((8, 8)) * 0.25
        np.add.at(counts, (states[:, i], states[:, i + 1]), 1)
        p = p @ (counts / counts.sum(1, keepdims=True))
        terms.append(p)
    return np.hstack(terms)


def arrays(panel):
    keys = []
    items = []
    geometry_blocks = []
    for c, r in sorted(panel.items()):
        options = sorted(r["offers"].items())
        if not options:
            continue
        keys.extend((c, k) for k, _ in options)
        batch = [item for _, item in options]
        items.extend(batch)
        geometry_blocks.append(geometry(batch))
    g = np.vstack(geometry_blocks)
    raw = np.array([x["raw"] for x in items])
    z = np.array([x["z"] for x in items], float)
    return keys, items, raw, g, z


def portfolio(train, test, clock):
    keys, items, raw, g, z = train
    test_keys, _, held, h, z1 = test
    groups = np.array([k[0] for k in keys])
    labels = [item["labels"][clock] for item in items]
    y = np.array([a["target"] for a in labels], float)
    history = np.array([a["history"] for a in labels], float)
    root = np.vstack([raw, held])
    allz = np.vstack([z, z1])
    sheaf = np.vstack([g, h])
    operator = dmd(history, allz)
    transfer = directed(history, allz)
    full = np.hstack([root, sheaf, operator, transfer])
    n = len(items)

    def fit(x, target, mode="direct", both=False):
        return scores(x[:n], target, x if both else x[n:], mode=mode, groups=groups)

    direct = fit(root, y, both=True)
    residual = y - direct[:n]
    shuffled = residual.copy()
    rng = np.random.default_rng(7719320)
    for c in np.unique(groups):
        k = np.where(groups == c)[0]
        shuffled[k] = residual[rng.permutation(k)]
    answer = {"price": np.tile(y.mean(0), (len(held), 1)), "direct": direct[n:]}
    answer["price"][:, 0] = held[:, 4]
    for name, j in [("sheaf", sheaf), ("dmd", operator), ("transfer", transfer)]:
        answer[name] = fit(np.hstack([root, j]), y)
    answer["normalized"] = fit(full, y, "normalized")
    answer["lift"] = fit(full, y, "spectral")
    for mode, err in (("spectral", residual), ("shuffle", shuffled)):
        answer[mode] = direct[n:] + fit(full, err, "spectral")
    answer["hybrid"] = (answer["spectral"] + answer["direct"]) / 2
    # A clock has a single no-donor reference per founder.
    cases = np.array([c for c, _ in test_keys])
    for c in np.unique(cases):
        idx = cases == c
        for prediction in answer.values():
            prediction[idx, 7] = prediction[idx, 7].mean()
    return answer


def result(case, parent, method, clock, price, before, values):
    a = np.asarray(values, dtype=float).copy()
    require(a.shape == (len(FIELDS),) and np.isfinite(a).all(), "bad forecast")
    a[1:6] = np.clip(a[1:6], 0, 1)
    a[6] = max(0.0, a[6]) * 1e6
    a[7] = max(0.0, a[7])
    gain = a[0]
    score = max(0.0, before - a[7] - gain)
    return {
        "case": case,
        "parent": parent,
        "method": method,
        "schedule": clock,
        "price": price,
        "score": round(float(score), 7),
        **{k: round(float(v), 7) for k, v in zip(FIELDS, a, strict=True)},
    }


def predict(training, held):
    train = arrays(training)
    test = arrays(held)
    keys, items, _, _, _ = test
    rows = []
    choices = []
    for s in CLOCKS:
        models = portfolio(train, test, s)
        for method in METHODS:
            nominations = {}
            for (case, p), item, q in zip(keys, items, models[method], strict=True):
                row = result(case, p, method, s, item["price"], item["before"], q)
                rows.append(row)
                nominations.setdefault(case, []).append(row)
            for c, group in sorted(held.items()):
                if c in nominations:
                    chosen = min(
                        nominations[c], key=lambda r: (-r["gain"], r["parent"])
                    )
                else:
                    before = group["before"]
                    chosen = result(
                        c,
                        "ordinary",
                        method,
                        s,
                        before,
                        before,
                        [0, 0, 0, CLOCKS[s][0], 0, 0, 0, 0],
                    )
                choices.append(chosen)
    return rows, choices


def pin(u, check):
    tic = time.process_time()
    root = u / "time"
    prior = read(root / "prior.json")
    fresh = read(root / "fresh.json")
    require(len(prior) == len(fresh) == 64, "founders")
    predictions, choices = predict(prior, fresh)
    files = [
        root / "plan.json",
        u / "policy/lock.json",
        u / "panel/roster.tsv",
        Path(__file__).resolve(),
        Path(__file__).with_name("memory_shared.py").resolve(),
        u.parent / OLD / "release/install/bin/larch3",
    ]
    for k in ("prior", "fresh"):
        files.extend(
            [root / f"{k}.json", root / f"{k}-inputs.json", root / f"{k}-cost.json"]
        )
        for f, pin in read(root / f"{k}-inputs.json").items():
            require(digest(Path(f)) == pin, "input migration")
            files.append(Path(f))
    for k, rows in [("predictions", predictions), ("decisions", choices)]:
        target = root / f"{k}.tsv"
        table(target, rows, check)
        files.append(target)
    target = root / "lock.json"
    files.append(root / "cost.json")
    if not check:
        fit = time.process_time() - tic
        earlier = {
            k: read(root / f"{k}-cost.json")["cpu_s"] for k in ("prior", "fresh")
        }
        write(
            root / "cost.json",
            {"cpu_s": sum(earlier.values()) + fit, "fit": fit, **earlier},
        )
    manifest = {str(p): digest(p) for p in set(files)}
    if check:
        require(read(target) == manifest, "lock drift")
    else:
        write(target, manifest)
    print(len(predictions), len(choices), digest(target), time.process_time() - tic)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("u", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    pin(args.u.resolve(), args.check)
