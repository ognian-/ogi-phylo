"""Secondary four-batch test. Every mechanism evolves its own restricted LP."""

import argparse
import csv
import json
import time
from pathlib import Path

import numpy as np
from foundry_face import Game, require
from foundry_signal import LEARNED, POLICIES, QUOTA, TRAIN, observe
from foundry_signal_grade import publish
from memory_carry import digest
from memory_shared import scores


def advance(game, model, observed, active, x, mass, prior):
    t = time.process_time()
    if model in ("rule", "history"):
        ids = np.setdiff1d(game.ids, active)
        s = (game.b - game.bank.rows @ x) / game.scale
        v = (
            s
            if model == "rule"
            else np.maximum(np.column_stack([*prior, s]), 0).sum(axis=1)
        )
        rank = ids[np.argsort(-v[ids], kind="stable")]
        return rank, time.process_time() - t, s
    features, ranks, times, s, setup = observe(game, active, x, mass, prior)
    if model in LEARNED:
        t = time.process_time()
        ids = np.sort(ranks["rule"])
        v = scores(**observed, held=features[ids], mode=model)
        rank = ids[np.argsort(-v, kind="stable")]
        return rank, setup + time.process_time() - t, s
    return ranks[model], times[model], s


def follow(root, case, check=False):
    started = time.process_time()
    src = root / "face" / case
    out = root / "signal" / case
    lock = json.loads((out / "freeze.json").read_text())
    model_path = root / "signal" / TRAIN / "model.npz"
    require(
        case != TRAIN
        and lock["model"] == digest(model_path)
        and lock["picks"] == digest(out / "frames.tsv")
        and lock["bank"] == digest(src / "bank.txt"),
        "pin",
    )
    game = Game(src / "bank.txt")
    observed = dict(np.load(model_path))
    initial = np.load(src / "initial.npy")
    with (out / "frames.tsv").open() as stream:
        first = {
            r["policy"]: r["ids"]
            for r in csv.DictReader(stream, delimiter="\t")
            if int(r["frame"]) == 0
        }
    load = time.process_time() - started
    results = []
    for policy in POLICIES:
        active = initial.copy()
        prior = []
        t = time.process_time()
        value, x, mass = game.solve(active)
        init = time.process_time() - t
        for j in range(4):
            t = time.process_time()
            rank, cpu, s = advance(game, policy, observed, active, x, mass, prior)
            prior.append(s)
            ids = rank[:QUOTA]
            require(len(np.setdiff1d(ids, active)) == QUOTA, "exact budget")
            joined = ",".join(map(str, ids))
            if j == 0:
                require(joined == first[policy], "first choice drift")
            active = np.union1d(active, ids)
            prep = time.process_time() - t
            t = time.process_time()
            price, x, mass = game.solve(active)
            refit = time.process_time() - t
            require(
                price >= value - 1e-6
                and np.max(np.abs(mass[np.setdiff1d(game.ids, active)])) == 0,
                "restricted refit",
            )
            results.append(
                {
                    "case": case,
                    "frame": j,
                    "policy": policy,
                    "ids": joined,
                    "before": value,
                    "after": price,
                    "gain": price - value,
                    "load_cpu": load,
                    "initial_cpu": init,
                    "forecast_cpu": cpu,
                    "prep_cpu": prep,
                    "refit_cpu": refit,
                    "elapsed_cpu": time.process_time() - started,
                }
            )
            value = price
        print(case, policy, value, round(time.process_time() - started, 3), flush=True)
    publish(out / "paths.tsv", results, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("cases", nargs="+", choices=("d3", "d4", "d7", "d10"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for case in args.cases:
        follow(args.root, case, args.check)
