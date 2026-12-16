"""Exploratory no-donor gate frozen from prior matched responses before active unblinding."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np

from active_panel_plan import CLOCKS, PREVIOUS
from construct_panel_donors import seal
from frontier_actions import digest, require, table
from memory_panel_grade import checkpoint
from reach_panel_runs import pin
from survive_predict import read_rows

FIELDS = (
    "before",
    "lift",
    "prefix",
    "wide",
    "first_gain",
    "follow_gain",
    "new",
    "joint_child",
    "gap_change",
    "penalty_end",
    "penalty_initial",
)
TARGETS = ("gate8", "gate64")


def features(rows):
    x = np.array([[float(r[k]) for k in FIELDS] for r in rows])
    x[:, 2:4] = np.log1p(x[:, 2:4])
    return x


def response(r):
    return np.array([int(r["score"]), checkpoint(r, 64_000_000)[0]])


def forecast(train, targets, held):
    counts = Counter(r["case"] for r in train)
    weights = np.array([1 / counts[r["case"]] for r in train])[:, None]
    x = features(train)
    center = np.average(x, axis=0, weights=weights[:, 0])
    sd = np.sqrt(np.average((x - center) ** 2, axis=0, weights=weights[:, 0]))
    sd[sd < 1e-10] = 1
    x = (x - center) / sd
    mean = np.average(targets, axis=0, weights=weights[:, 0])
    beta = np.linalg.solve(
        x.T @ (x * weights) + 8 * np.eye(x.shape[1]), x.T @ ((targets - mean) * weights)
    )
    return mean + (features(held) - center) / sd @ beta


def main(u, check):
    root = u / "panel"
    t = u / "temporal"
    hist = u.parent / PREVIOUS / "panel"
    pin(hist / "audit.json")
    pin(root / "sample.json")
    files = [
        hist / "history.tsv",
        t / "prior-features.tsv",
        t / "fresh-features.tsv",
        root / "sample.tsv",
        root / "snapshots.tsv",
        root / "sample.json",
        Path(__file__),
        Path(__file__).with_name("memory_panel_grade.py"),
    ]
    history = {(r["case"], r["parent"], r["schedule"]): r for r in read_rows(files[0])}
    train, held, sample, founders = map(read_rows, files[1:5])
    require(
        len(train) == 165
        and len(held) == len(sample)
        and {(r["case"], r["parent"]) for r in held}
        == {(r["case"], r["parent"]) for r in sample},
        "incorrect model roster",
    )
    predictions = []
    decisions = []
    for clock in CLOCKS:
        y = np.stack(
            [
                response(history[r["case"], "ordinary", clock])
                - response(history[r["case"], r["parent"], clock])
                for r in train
            ]
        )
        pred = forecast(train, y, held)
        for k, method in enumerate(TARGETS):
            choices = defaultdict(list)
            for r, delta in zip(held, pred[:, k], strict=True):
                item = {
                    "case": r["case"],
                    "parent": r["parent"],
                    "schedule": clock,
                    "method": method,
                    "gain": round(float(delta), 7),
                }
                predictions.append(item)
                choices[r["case"]].append((-item["gain"], r["parent"]))
            for spec in founders:
                case = spec["case"]
                value, parent = min([(0, "ordinary"), *choices[case]])
                decisions.append(
                    {
                        "case": case,
                        "method": method,
                        "schedule": clock,
                        "parent": parent,
                        "gain": -value,
                    }
                )
    for key, rows in [("predictions", predictions), ("decisions", decisions)]:
        path = root / ("gate-" + key + ".tsv")
        table(path, rows, check=check or path.exists())
        files.append(path)
    seal(root / "gate.json", files, check)
    print(digest(root / "gate.json"), len(predictions), len(decisions), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
