"""Reconstruct earlier paid producer states and score on unseen warm founders."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
from foundry_time import predict
from foundry_time_data import CLOCKS, OLD, Physical, action, trajectory
from foundry_time_scaled import adjusted
from frontier_actions import digest, read, require, table, write
from phase_tie_repair import snapshot
from survive_predict import read_rows


def previous(u):
    m = u.parent / "atg-memory.Vqv2L2c4"
    a = u.parent / OLD
    files = [
        m / "policy/roster.tsv",
        m / "temporal/fresh/parents.tsv",
        m / "panel/history.tsv",
        m / "panel/jobs.tsv",
        a / "temporal/prior-stages.tsv",
    ]
    roster, offers, history, jobs, stages = map(read_rows, files)
    pairs = {(r["case"], r["parent"]): r for r in offers}
    results = {(r["case"], r["parent"], r["schedule"]): r for r in history}
    visits = defaultdict(list)
    for r in jobs:
        visits[r["case"], r["parent"], r["schedule"], int(r["pair"])].append(r["kind"])
    charts = defaultdict(list)
    for r in stages:
        charts[r["case"], r["parent"]].append(r)
    require(len(charts) == 165, "memory coverage")
    data = {}
    for row in roster:
        c = row["case"]
        g = Physical(ft.data(f"literal-7719318/{c}"))
        source = Path(row["snapshot"]) / "witness.pb"
        files.append(source)
        initial, _, before = snapshot(source)
        batch = {}
        for key in sorted(k for k in charts if k[0] == c):
            _, p = key
            pair = pairs[key]
            donors = [Path(pair[k]) for k in ("neutral", "child")]
            files.extend(donors)
            candidates = [initial, *(snapshot(f)[0] for f in donors)]
            item, (start, new, strict, baseline) = action(
                g, initial, candidates, charts[key]
            )
            item["labels"] = {}
            for s in CLOCKS:
                ordinary = int(results[c, "ordinary", s]["score"])
                outcome = results[c, p, s]
                require(item["price"] == int(outcome["arrival"]), "memory quote")
                history = [item["z"]]
                for i in range(4):
                    f = (
                        m
                        / "panel/branches"
                        / c
                        / p
                        / s
                        / "run"
                        / f"search-{i:06}"
                        / "witness.pb"
                    )
                    files.append(f)
                    shape, _, score = snapshot(f)
                    require(
                        g.price(shape) == score == int(outcome[f"search{i + 1}"]),
                        "memory witness",
                    )
                    who = visits[c, p, s, i + 1]
                    require(len(who) == 2, "job coverage")
                    history.append(
                        trajectory(
                            g,
                            shape,
                            start,
                            new,
                            strict,
                            before - score,
                            baseline,
                            who.count("paths"),
                            who.count("paid"),
                        )
                    )
                gain = ordinary - int(outcome["score"])
                y = [
                    gain,
                    int(gain > 0),
                    history[-1][4],
                    *(int(any(v[k] for v in history[1:])) for k in (6, 7, 5)),
                    int(outcome["work"]) / 1e6,
                    before - ordinary,
                ]
                item["labels"][s] = {"history": history, "target": y}
            batch[p] = item
        data[c] = {"before": before, "offers": batch}
    return data, {str(k): digest(k) for k in files}


def split(panel, fold):
    test = {k: r for k, r in panel.items() if int(k.split("-")[-1]) % 8 == fold}
    train = {k: r for k, r in panel.items() if k not in test}
    return train, test


def blinding(held):
    return {
        c: {
            **r,
            "offers": {
                k: {j: v for j, v in x.items() if j != "labels"}
                for k, x in r["offers"].items()
            },
        }
        for c, r in held.items()
    }


def run(u, check):
    tic = time.process_time()
    root = u / "time"
    memory, pins = previous(u)
    for key, value in (("memory", memory), ("memory-inputs", pins)):
        target = root / f"{key}.json"
        if check:
            require(read(target) == value, "memory drift")
        else:
            write(target, value)
    active = read(root / "prior.json")
    scaled = read(root / "prior-scaled.json")
    transfer = predict(memory, blinding(active))[0]
    table(root / "memory-transfer.tsv", transfer, check)
    print("memory", len(transfer), time.process_time() - tic, flush=True)
    records, alternate = [], []
    for i in range(8):
        training, held = split(active, i)
        records.extend(predict(training, blinding(held))[0])
        earlier, other = split(scaled, i)
        for s in CLOCKS:
            alternate.extend(adjusted(earlier, blinding(other), s))
    table(root / "warm.tsv", records, check)
    table(root / "warm-scaled.tsv", alternate, check)
    print(
        "crossfit", len(records), len(alternate), time.process_time() - tic, flush=True
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.u.resolve(), args.check)
