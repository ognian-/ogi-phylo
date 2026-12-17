"""Fit on the previous cohort and freeze quota policies before any label admission."""

import argparse
import time
from pathlib import Path

import numpy as np
from frontier_actions import digest, read, require, table, write
from futures_race_model import (
    METHODS,
    OLDSEED,
    SEED,
    STAGES,
    predict,
    response,
    train,
    votes,
)
from futures_race_profile import owner, packet
from preserve_race_lock import seal
from reach_panel_runs import pin
from survive_predict import read_rows


def store(p, data, check):
    if not check and not p.exists():
        write(p, data)
    require(read(p) == data, "changed design")


def load(root):
    with np.load(root / "frozen.npz", allow_pickle=False) as data:
        return {
            stage: {
                k.split("/")[1]: v for k, v in data.items() if k.startswith(stage + "/")
            }
            for stage in STAGES
        }


def fit(f, check):
    root = f / "race"
    old = f.parent / "atg-stitches.OhN7cZKH/rights"
    files = [
        root / "plan.json",
        f / "rights/plan.json",
        old / "grade/all-trials.tsv",
        Path(__file__).resolve(),
        *[
            Path(__file__).with_name(k + ".py").resolve()
            for k in (
                "futures_race_profile",
                "futures_race_model",
                "preserve_fit",
                "preserve_race_lock",
                "memory_shared",
                "phase_tie_repair",
                "repairs_rights",
                "repairs_rights_chart",
                "frontier_trials",
            )
        ],
    ]
    plan = read(root / "plan.json")
    require(
        tuple(plan["methods"]) == METHODS and plan["seed"] == SEED, "wrong protocol"
    )
    tic = time.process_time()
    labels = {(owner(r), r["mode"]): r for r in read_rows(old / "grade/all-trials.tsv")}
    history = list(packet(old, OLDSEED, files))
    for row in history:
        row["target"] = response(labels[owner(row), "tbr"], labels[owner(row), "race"])
    record = root / "history.json"
    store(record, history, check)
    models = {s: train([r for r in history if r["stage"] == s]) for s in STAGES}
    path = root / "frozen.npz"
    if not check and not path.exists():
        np.savez(
            path,
            **{s + "/" + k: v for s, model in models.items() for k, v in model.items()},
        )
    for s, model in load(root).items():
        for k, v in model.items():
            np.testing.assert_allclose(v, models[s][k], atol=1e-8, rtol=1e-9)
    tracking = root / "training.json"
    if not check and not tracking.exists():
        write(
            tracking,
            {
                "seconds": time.process_time() - tic,
                "digest": digest(path),
                "rows": len(history),
            },
        )
    seal(root, [*files, record, path, tracking], "training_seal", check)
    print(read(tracking))


def issue(f, check):
    root = f / "race"
    menu = f / "rights/menu.json"
    files = [
        root / "training_seal.json",
        menu,
        root / "frozen.npz",
        root / "plan.json",
        Path(__file__).resolve(),
    ]
    pin(menu)
    pin(root / "training_seal.json")
    tic = time.process_time()
    models = load(root)
    rows = list(packet(f / "rights", SEED, files))
    path = root / "design.json"
    store(path, rows, check)
    files.append(path)
    predictions = []
    decisions = []
    for s in STAGES:
        scores = list(predict(models[s], [r for r in rows if r["stage"] == s]))
        predictions.extend(scores)
        decisions.extend(votes(scores))
    for k, data in (("predictions", predictions), ("decisions", decisions)):
        path = root / (k + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
    cost = root / "cost.json"
    if not check and not cost.exists():
        elapsed = time.process_time() - tic
        old = read(root / "training.json")["seconds"]
        write(
            cost,
            {"prior": old, "current": elapsed, "cpu_s": old + elapsed, "prepaid": 8.0},
        )
    print(read(cost), flush=True)
    require(read(cost)["cpu_s"] <= 8, "forecast tariff")
    seal(root, [*files, cost], "lock", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("f", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    fit(args.f.resolve(), args.check)
    issue(args.f.resolve(), args.check)
