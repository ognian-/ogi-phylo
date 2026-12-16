"""Forecast a single unknown integer panel debit before pricing any held panel.

Train on d2 and d8 and transfer to d6 and d10. Acquiring one six-tip
panel means enumerating 945 common binary shapes. The acquisition rule
has access to panel observations, the normal, and the incoming LP point.
"""

import argparse
from functools import cache
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_records_bank as banks
import memory_shared as shared
import numpy as np
import reach_records as rr
from construct_records import encode, require, sha
from flow_shape_check import sankoff
from resume_records import inventory
from scipy.sparse import csr_matrix, vstack

SEED = 290037
COUNT = 512
SLOTS = 64
TIPS = 6
TRAIN = ("d2", "d8")
HELD = ("d6", "d10")


def feature(patterns, weights):
    """The first column is the reference. Each row is a categorical character."""
    size = patterns.shape[1]
    states = np.array([len(set(p)) - 1 for p in patterns])
    tails = np.array([size - np.bincount(p).max() for p in patterns])
    # A common star can independently use the most frequent symbol at each site.
    cap = int((tails - states) @ weights)
    # Enter each joint cell. Apply this bound in layers for integer weights.
    bound = 0
    for level in range(1, max(weights) + 1):
        ids = weights >= level
        bound += max(
            0, len(set(zip(*patterns[ids], strict=True))) - 1 - int(states[ids].sum())
        )
    # Pair incompatibility is measured by cycles in the bipartite graph.
    conflicts = []
    for i, p in enumerate(patterns):
        for j in range(i):
            q = patterns[j]
            edges = set(zip(p, q, strict=True))
            graph = {}
            for x, y in edges:
                graph.setdefault(int(x), set()).add(4 + int(y))
                graph.setdefault(4 + int(y), set()).add(int(x))
            components = 0
            remaining = set(graph)
            while remaining:
                visit = {remaining.pop()}
                components += 1
                while visit:
                    new = graph[visit.pop()] & remaining
                    remaining -= new
                    visit |= new
            cycles = len(edges) - len(graph) + components
            conflicts.append(cycles * min(weights[i], weights[j]))
    distances = (
        (patterns[:, :, None] != patterns[:, None, :]) * weights[:, None, None]
    ).sum(axis=0)
    positive = distances[distances > 0]
    return np.array(
        [
            bound,
            cap,
            len(patterns),
            weights.sum(),
            states.sum(),
            tails.sum(),
            states.max(),
            tails.min(),
            tails.max(),
            max(conflicts),
            sum(conflicts),
            np.count_nonzero(conflicts),
            len(set(zip(*patterns, strict=True))),
            positive.min(),
            positive.mean(),
            positive.max(),
        ],
        float,
    )


def menu(folder, seed):
    codes = np.array(rr.columns(*rr.data(folder / "source.pb")), np.uint8)
    bank = banks.load(folder / "base.txt")
    objective, x, _ = rr.solve(bank)
    require(np.min(bank.rows @ x - bank.rhs) >= -1e-6, "infeasible prefix")
    rng = np.random.default_rng(seed)
    leaves = codes.shape[1] - 1
    # Draw anchor sites that vary beyond the singleton floor. Build a panel
    # containing two non-reference occurrences, then find informative partners.
    ids = np.where(np.count_nonzero(codes, axis=1) > codes.max(axis=1))[0]
    known = set()
    for i in range(len(bank.rhs)):
        cells = bank.rows.getrow(i)
        if max(cells.indices, default=0) < bank.sites:
            known.add(tuple(sorted(zip(cells.indices, cells.data, strict=True))))
    items = []
    for _ in range(COUNT * 100):
        j = rng.choice(ids)
        tips = set(
            map(int, rng.choice(np.flatnonzero(codes[j]), size=2, replace=False))
        )
        while len(tips) < TIPS:
            tips.add(int(rng.integers(1, leaves + 1)))
        tips = sorted(tips)
        data = codes[np.ix_(ids, [0, *tips])]
        tail = 7 - np.maximum.reduce([(data == v).sum(axis=1) for v in range(4)])
        cost = sum((data == v).any(axis=1).astype(int) for v in range(4)) - 1
        useful = ids[tail > cost]
        if len(useful) < 3:
            continue
        width = min(len(useful), int(rng.integers(3, 7)))
        pick = useful[np.argsort(x[useful] + rng.random(len(useful)) * 1.5)[:width]]
        chosen = sorted(map(int, pick))
        w = np.ones(width, np.int64)
        if len(items) % 2:
            w[int(rng.integers(width))] = 2
        norm = tuple(zip(chosen, map(int, w), strict=True))
        if norm in known:
            continue
        key = codes[np.ix_(chosen, [0, *tips])]
        f = feature(key, w)
        price = float(x[chosen] @ w)
        if f[1] <= price + 1e-8 or f[0] == f[1]:
            continue
        known.add(norm)
        items.append(
            {
                "normal": norm,
                "ranks": [k - 1 for k in tips],
                "price": price,
                "features": f.tolist(),
            }
        )
        if len(items) == COUNT:
            break
    require(len(items) == COUNT, "panel roster")
    return codes, bank, objective, items


@cache
def vector(key):
    # Sankoff needs state indices. The reference is in position zero.
    all_values = np.asarray(key).reshape((-1, 1))
    return sankoff(all_values[1:], all_values[0])[:, 0] - (len(set(key)) - 1)


def grade(codes, items):
    values = []
    for a in items:
        ids = [0, *(t + 1 for t in a["ranks"])]
        b = int(
            min(sum(w * vector(tuple(map(int, codes[j, ids]))) for j, w in a["normal"]))
        )
        low, cap = a["features"][:2]
        require(low <= b <= cap, "bad panel envelope")
        values.append(b)
    return np.array(values)


def law(raw, cap):
    """Project nonnegative mass onto possible increments before scoring."""
    mass = np.maximum(0.0, raw)
    mass[np.arange(mass.shape[1])[None, :] > cap[:, None]] = 0
    mass[mass.sum(axis=1) == 0, 0] = 1
    return mass / mass.sum(axis=1)[:, None]


def forecast(x, y, held, prices, groups):
    # A common distribution gives consistent answers for every threshold
    # queried on this normal. Ignore impossible increments at prediction time.
    h = held[:, 0]
    increments = (y - x[:, 0]).astype(int)
    target = np.eye(1 + int(increments.max()))[increments]
    rng = np.random.default_rng(SEED)
    values = h[:, None] + np.arange(target.shape[1])[None, :]
    estimates = {
        "random": rng.random(len(h)),
        "floor": h - prices,
        "cap": held[:, 1] - prices,
    }
    for mode in shared.MODES:
        raw = shared.scores(x, target, held, mode, SEED, groups=groups)
        p = law(raw, held[:, 1] - h)
        estimates[mode] = (p * np.maximum(0, values - prices[:, None])).sum(axis=1)
    return {
        k: np.argsort(-v, kind="stable")[:SLOTS].tolist() for k, v in estimates.items()
    }


def refit(bank, items, b, ids):
    rows = csr_matrix((len(ids), bank.columns), dtype=int).tolil()
    for i, k in enumerate(ids):
        for j, w in items[k]["normal"]:
            rows[i, j] = w
    after = banks.Bank(
        bank.sites,
        bank.base,
        vstack([bank.rows, rows], format="csr"),
        np.r_[bank.rhs, b[ids]],
        bank.labels,
    )
    value, x, _ = rr.solve(after)
    require((after.rows @ x - after.rhs).min() >= -1e-6, "infeasible refit")
    return value


def run(study, out):
    out.mkdir()
    panels = {}
    for i, name in enumerate((*TRAIN, *HELD)):
        folder = study / "growth/main" / name
        panels[name] = menu(folder, SEED + i)
        (out / (name + ".json")).write_bytes(
            encode(
                {
                    "pins": {
                        f: sha((folder / f).read_bytes())
                        for f in ("source.pb", "base.txt")
                    },
                    "prefix": panels[name][2],
                    "actions": panels[name][3],
                }
            )
        )

    def features(name):
        return np.array([a["features"] for a in panels[name][3]])

    def actual(name):
        return grade(panels[name][0], panels[name][3])

    x = np.vstack([features(n) for n in TRAIN])
    y = np.concatenate([actual(n) for n in TRAIN])
    groups = np.repeat(np.arange(len(TRAIN)), COUNT)
    choices = {}
    for name in HELD:
        price = np.array([a["price"] for a in panels[name][3]])
        choices[name] = forecast(x, y, features(name), price, groups)
    (out / "choices.json").write_bytes(encode(choices))
    results = {}
    for name in HELD:
        _, bank, obj, items = panels[name]
        b = actual(name)
        price = np.array([a["price"] for a in items])
        margins = np.maximum(b - price, 0)
        arms = dict(
            **choices[name],
            oracle=np.argsort(-margins, kind="stable")[:SLOTS].tolist(),
            all=list(range(COUNT)),
        )
        results[name] = {}
        for mode, ids in arms.items():
            value = refit(bank, items, b, ids)
            results[name][mode] = {
                "hits": int((margins[ids] > 1e-8).sum()),
                "margin": float(margins[ids].sum()),
                "gain": value - obj,
                "unique_vs_direct": sum(
                    bool(margins[k] > 1e-8) for k in set(ids) - set(arms["direct"])
                ),
            }
        (out / (name + "-labels.json")).write_bytes(encode(b.tolist()))
        lines = []
        for a, v in zip(items, b, strict=True):
            if not v:
                continue
            terms = [z for j, w in a["normal"] for z in (j + 1, w)]
            lines.append(
                " ".join(
                    map(str, ["Q", TIPS, len(a["normal"]), v, *a["ranks"], *terms])
                )
            )
        if lines:
            (out / (name + ".txt")).write_text(
                f"PROJECTIONS1 {bank.sites} {len(lines)}\n" + "\n".join(lines) + "\n"
            )
    (out / "results.json").write_bytes(encode(results))
    print(results)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    folder = args.study / "debit"
    if args.check:
        with TemporaryDirectory() as tmp:
            replay = Path(tmp) / "debit"
            run(args.study, replay)
            require(inventory(replay) == inventory(folder), "debit replay")
    else:
        run(args.study, folder)
