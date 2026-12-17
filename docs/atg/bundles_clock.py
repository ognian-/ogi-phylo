"""Pre-continuation policy lock and forecasts of verified publication opportunities."""

import argparse
import time
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

import numpy as np
from bundles_clock_data import CAPS, METHODS, fresh
from foundry_time import dmd
from foundry_time_factors import lift
from frontier_actions import digest, read, require, table, write
from memory_shared import scores


def group(items):
    batches = defaultdict(list)
    for i, a in enumerate(items):
        batches[a["case"]].append(i)
    for idx in batches.values():
        idx.sort(key=lambda i: (items[i]["score"], items[i]["arm"]))
    return batches


def random_key(c, a):
    return sha256(f"7719321|{c}|{a}".encode()).hexdigest()


def features(x):
    logs = np.log1p(
        [
            x[k]
            for k in ("j1", "j2", "work", "verify_work", "producer_work", "chart_work")
        ]
    )
    return [
        x[k]
        for k in (
            "score",
            "nodes",
            "edges",
            "strict",
            "sum_gain",
            "max_gain",
            "paths",
            "paid",
        )
    ] + list(logs)


def standardized(x, n):
    t = x[:n]
    return np.clip((x - t.mean(0)) / np.maximum(t.std(0), 0.05), -4, 4)


def neighbors(dist):
    # A finite analogue distribution, with both entry clocks from the same founder.
    top = np.argsort(dist, kind="stable")[:64]
    weights = np.exp(
        -(dist[top] - dist[top[0]]) / max(0.1, dist[top[-1]] - dist[top[0]]) * 3
    )
    return top, weights / weights.sum()


def simulate(a, b, g, h, gap, room):
    # Input work arrays are cumulative within each arm from its first restart.
    # At t=6 and 8 subtract the first segment already charged.
    incumbent = a.copy()
    incumbent[:, 1:] += b[:, :1]
    challenger = b.copy()
    challenger[:, 0] += a[:, 0]
    challenger[:, 1:] += a[:, 2:3]
    lead = np.max(np.where(incumbent <= room, g, 0.0), axis=1)
    extra = np.max(np.where(challenger <= room, h - gap, 0.0), axis=1)
    return (
        np.maximum(lead, extra),
        (challenger[:, 0] <= room),
        (challenger[:, 2] <= room),
        extra > lead,
    )


def forecast(train, test):
    rows = train + test
    n = len(train)
    groups = group(train)
    founder = np.array([r["case"] for r in train])
    data = np.array([features(r) for r in rows], float)
    z = standardized(data, n)
    obs = np.array([r["labels"]["history"] for r in train], float)
    root = np.array([[r["j1"] + r["j2"], r["paths"], r["paid"]] for r in rows], float)
    require(np.array_equal(obs[:, 0], root[:n]), "prefix history")
    future = dmd(obs, root)
    y = {
        k: np.array([r["labels"][k] for r in train], float)
        for k in ("gain", "work", "cpu", "wall")
    }
    target = y["gain"][:, -1]
    dyn = np.hstack([root, future])
    blocks = np.array([r["blocks"] for r in rows], float)
    spectral = np.hstack([data, dyn, blocks])

    def fit(x):
        return np.maximum(0, scores(x[:n], target, x[n:], groups=founder))

    q = {
        "dmd": fit(dyn),
        "latest": fit(root),
        "structural": fit(data),
        "spectral": np.clip(
            lift(spectral, founder)(target)[n:], 0, np.quantile(target, 0.99)
        ),
    }
    pairs = np.array(
        [
            (i, j)
            for idx in groups.values()
            for pos, i in enumerate(idx)
            for j in idx[pos + 1 :]
        ]
    )
    diffs = np.array([train[j]["score"] - train[i]["score"] for i, j in pairs], float)
    predictions = []
    for i, r in enumerate(test):
        distance = np.mean((z[:n] - z[n + i]) ** 2, axis=1)
        idx, w = neighbors(distance)
        item = {
            "case": r["case"],
            "arm": r["arm"],
            "score": r["score"],
            **{k: float(v[i]) for k, v in q.items()},
        }
        for k, m in y.items():
            stages = (4, 6, 8) if k in ("gain", "work") else (4, 8)
            for s, pred in zip(stages, w @ m[idx], strict=True):
                item[f"{k}{s}"] = float(pred)
        for limit in (16, 32, 64, 128):
            item[f"p4_{limit}"] = float(w @ (y["work"][idx, 0] <= limit * 1e6))
        predictions.append(item)
    contests = []
    decisions = []
    for case, idx in group(test).items():
        first, *menu = idx
        base = test[first]
        bill = base["bootstrap"] + sum(test[k]["work"] for k in idx)
        contests_by_arm = {}
        for j in menu:
            gap = test[j]["score"] - base["score"]
            left = np.mean((z[pairs[:, 0]] - z[n + first]) ** 2, axis=1)
            right = np.mean((z[pairs[:, 1]] - z[n + j]) ** 2, axis=1)
            nearest, w = neighbors(
                left + right + 0.4 * (np.log1p(gap) - np.log1p(diffs)) ** 2
            )
            a, b = pairs[nearest].T
            row = {
                "case": case,
                "incumbent": base["arm"],
                "parent": test[j]["arm"],
                "bill": bill,
                "gap": gap,
            }
            for limit in (*CAPS, "full"):
                room = np.inf if limit == "full" else 1e6 * limit - bill
                vals = simulate(
                    y["work"][a], y["work"][b], y["gain"][a], y["gain"][b], gap, room
                )
                for k, v in zip(("save", "p4", "p8", "cross"), vals, strict=True):
                    row[f"{k}_{limit}"] = float(w @ v)
            contests_by_arm[j] = row
            contests.append(row)
        for method in METHODS:

            def rank(i, m=method, c=case, proposals=contests_by_arm):
                p = predictions[i]
                common = (p["score"], p["arm"])
                if m == "price":
                    return common
                if m == "random":
                    return (random_key(c, p["arm"]), *common)
                if m == "verified":
                    return (
                        -proposals[i]["save_256"],
                        -proposals[i]["save_full"],
                        *common,
                    )
                return (p["score"] - p[m], *common)

            j = min(menu, key=rank)
            decisions.append(
                {
                    "case": case,
                    "method": method,
                    "parent": test[j]["arm"],
                    "incumbent": base["arm"],
                }
            )
    return predictions, contests, decisions


def run(r, check):
    root = r / "clock"
    tick = time.process_time()
    train = read(root / "prior.json")
    test, files = fresh(r)
    setup = time.process_time() - tick
    pred, contests, decisions = forecast(train, test)
    require(
        len(pred) == 256 and len(contests) == 192 and len(decisions) == 320, "support"
    )
    files.extend(
        [
            Path(__file__).resolve(),
            *[
                Path(__file__).with_name(k + ".py").resolve()
                for k in (
                    "bundles_clock_data",
                    "foundry_time",
                    "foundry_time_factors",
                    "memory_shared",
                )
            ],
            root / "prior.json",
            root / "prior-cost.json",
            root / "prior-inputs.json",
            r / "paired/lock.json",
        ]
    )
    for f, sha in read(root / "prior-inputs.json").items():
        require(digest(Path(f)) == sha, "changed historical input")
        files.append(Path(f))
    for key, batch in (
        ("features", test),
        ("predictions", pred),
        ("contests", contests),
        ("decisions", decisions),
    ):
        path = root / f"{key}.tsv"
        table(path, batch, check)
        files.append(path)
    cost = root / "cost.json"
    files.append(cost)
    old = read(root / "prior-cost.json")["cpu_s"]
    pins = {str(p): digest(p) for p in set(files) if p != cost}
    if not check:
        total = time.process_time() - tick
        write(
            cost,
            {
                "prior": old,
                "features": setup,
                "forecast": total - setup,
                "cpu_s": old + total,
            },
        )
    pins[str(cost)] = digest(cost)
    path = root / "lock.json"
    if check:
        require(read(path) == pins, "clock lock drift")
    else:
        staging = root / "lock.part"
        write(staging, pins)
        staging.rename(path)
    print(len(decisions), digest(path), time.process_time() - tick, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    if args.watch:
        deadline = time.monotonic() + 900
        while not (args.r / "panel/prefix.tsv").is_file():
            require(time.monotonic() < deadline, "prefix waiting")
            time.sleep(0.5)
    run(args.r.resolve(), args.check)
