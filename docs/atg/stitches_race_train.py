"""Reconstruct the physical two-to-four response predictors on historical interventions."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
import numpy as np
from foundry_time_data import Physical
from frontier_actions import digest, read, require, write
from phase_tie_repair import snapshot
from preserve_fit import fit
from preserve_race_lock import seal
from reach_panel_runs import pin
from repairs_race_late import designs, targets, truth
from survive_predict import read_rows

OLD = (("atg-turns.jvVVmx1v", 7719458, 107), ("atg-repairs.F9LZ0XcE", 7719459, 118))


def witness(g, row, files, cache):
    path = Path(row["witness"])
    if path not in cache:
        files.append(path)
        shape, _, price = snapshot(path)
        require(g.price(shape) == price, "unverified topology")
        groups, blocks = g.state(shape)
        cache[path] = {
            "score": price,
            "keys": g.swaps(shape),
            "groups": groups,
            "blocks": blocks,
        }
    require(int(row["score"]) == cache[path]["score"], "unmatched price")
    return cache[path]


def historical(old, seed, files):
    live = old / "panel/live"
    pin(live / "summary.json")
    files.extend(
        [live / "summary.json", old / "race/forecasts.tsv", old / "race/follow.tsv"]
    )
    calls = {q["folder"]: q for q in read_rows(live / "calls.tsv")}
    roots = defaultdict(dict)
    for r in read_rows(live / "usages.tsv"):
        if r["method"].startswith("candidate-") and r["step"] in ("step0", "step2"):
            roots[r["case"], r["method"].removeprefix("candidate-")][
                r["arm"], r["step"]
            ] = calls[r["folder"]]
    outcomes = truth(old)
    records = []
    previous = None
    for q in read_rows(old / "race/forecasts.tsv"):
        c, x, y = q["case"], q["leader"], q["parent"]
        label = outcomes[c, y]
        if label["net8"] == "":
            continue
        if previous != c:
            previous = c
            g = Physical(ft.data(f"literal-{seed}/{c}"))
            cache = {}
        states = []
        for step in ("step0", "step2"):
            for arm in (x, y):
                row = roots[c, y][arm, step]
                require(
                    row["complete"] == "1" and row["jobs"] == "2", "incomplete training"
                )
                states.append(witness(g, row, files, cache))
        data = designs(*states, y)
        current = data["absolute"][0]
        u, v = targets(label, current)
        records.append(
            {
                "case": f"{seed}/{c}",
                "parent": y,
                **{name: list(map(int, data[name])) for name in ("static", "dynamic")},
                "response": [u - current, v - current, max(0, v) - max(0, current)],
            }
        )
    return records


def fit_models(records):
    return {
        name: fit(
            [{"case": p["case"], "x": p[name], "y": p["response"]} for p in records]
        )
        for name in ("static", "dynamic")
    }


def load(root):
    with np.load(root / "fitted.npz", allow_pickle=False) as data:
        return {
            name: {k.split("/")[1]: data[k] for k in data if k.startswith(name + "/")}
            for name in ("static", "dynamic")
        }


def train(w, check):
    root = w / "race"
    files = [
        root / "plan.json",
        Path(__file__).resolve(),
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
                "repairs_race_late",
                "preserve_fit",
                "memory_shared",
                "foundry_time_data",
                "phase_tie_repair",
                "frontier_trials",
                "active_temporal_compact",
            )
        ],
    ]
    records = []
    start = time.process_time()
    for name, seed, n in OLD:
        batch = historical(w.parent / name, seed, files)
        require(len(batch) == n, "prior support")
        records.extend(batch)
    models = fit_models(records)
    fitted = root / "fitted.npz"
    if not check and not fitted.exists():
        np.savez(
            fitted,
            **{name + "/" + k: v for name, m in models.items() for k, v in m.items()},
        )
    for name, m in load(root).items():
        for k, v in m.items():
            np.testing.assert_allclose(v, models[name][k], atol=1e-10, rtol=1e-12)
    training = root / "examples.json"
    if not check and not training.exists():
        write(training, records)
    require(records == read(training), "old records changed")
    cost = root / "training.json"
    if not check and not cost.exists():
        write(
            cost,
            {
                "cpu_s": time.process_time() - start,
                "old_examples": len(records),
                "weights": digest(fitted),
            },
        )
    seal(root, [*files, cost, fitted, training], "train", check)
    print(read(cost), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    train(args.w.resolve(), args.check)
