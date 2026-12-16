"""Exploratory access-count ablation using the registered producer model and ordinary arm."""

import argparse
from pathlib import Path

import numpy as np

import shift_spectral
from construct_panel_donors import seal
from frontier_actions import read, require, table
from shift_panel_fresh import SEED
from survive_predict import read_rows


def rights(row):
    counts = {k: int(v) for k, v in row.items() if k not in ("seed", "case")}
    return [
        counts["new_partitions"],
        counts["new_edges"],
        counts["unblocked"],
        counts["new_marks"],
        counts["max_cover"],
        counts["new_aliases"],
        *(counts["post_" + s] - counts["pre_" + s] for s in ("D", "E", "P")),
    ]


def evaluate(rows, seed):
    history = [r for r in rows if r["seed"] != seed and r["seed"] < SEED]
    held = sorted([r for r in rows if r["seed"] == seed], key=lambda r: r["case"])
    require(len(held) == 64 and len(history) in (192, 256), "partial population")
    result = []
    for mode in ("clock", "direct", "rights", "combined", "permuted"):
        model = shift_spectral.fit(history, mode)
        for r in held:
            prediction = shift_spectral.forecast(model, r, mode, "ordinary")
            y = r["target"]
            result.append(
                {
                    "seed": seed,
                    "case": r["case"],
                    "model": mode,
                    "actual": y,
                    "gain": prediction["gain4"],
                    "squared": (y - prediction["gain4"]) ** 2,
                }
            )
    return result


def inputs(q):
    root = q / "panel"
    dataset = read(q / "spectral/features.json")
    access = {
        (int(r["seed"]), r["case"]): rights(r) for r in read_rows(root / "access.tsv")
    }
    actual = {
        r["case"]: r
        for r in read_rows(q / "policy/history.tsv")
        if r["method"] == "ordinary"
    }
    rows = dataset["history"] + dataset["held"]
    require(len(rows) == len(access) == 320 and len(actual) == 64, "wrong cohort")
    for seed in range(SEED - 4, SEED + 1):
        block = sorted([r for r in rows if r["seed"] == seed], key=lambda r: r["case"])
        names = [r["case"] for r in block]
        shuffled = np.random.default_rng(seed).permutation(names)
        for r, other in zip(block, shuffled, strict=True):
            c = r["case"]
            data = r["features"]
            data["rights"] = access[seed, c]
            data["combined"] = data["direct"] + data["rights"]
            data["permuted"] = data["direct"] + access[seed, other]
            r["candidate_id"] = "hold" if seed == SEED else "historical"
            if seed == SEED:
                a = actual[c]
                require(
                    r["score"] == int(a["arrival"]) and int(a["jobs"]) == 8,
                    "wrong held start",
                )
                r["target"] = int(a["arrival"]) - int(a["score"])
            else:
                r["target"] = sum(gain for _, gain, _ in r["jobs"])
    return rows


def main(q, check):
    root = q / "panel"
    rows = inputs(q)
    predictions = [
        p for seed in range(SEED - 4, SEED + 1) for p in evaluate(rows, seed)
    ]
    registered = {
        (r["case"], r["model"]): float(r["gain4"])
        for r in read_rows(q / "spectral/predictions.tsv")
        if r["method"] == "ordinary"
    }
    for r in predictions:
        if r["seed"] == SEED and r["model"] in ("clock", "direct"):
            require(r["gain"] == registered[r["case"], r["model"]], "changed control")
    path = root / "access-predictions.tsv"
    table(path, predictions, check=check or path.exists())
    seal(
        root / "access-forecast.json",
        [
            Path(__file__),
            Path(shift_spectral.__file__),
            q / "spectral/features.json",
            q / "spectral/predictions.tsv",
            q / "policy/history.tsv",
            root / "access.tsv",
            path,
        ],
        check,
    )
    for mode in ("clock", "direct", "rights", "combined", "permuted"):
        print(
            mode,
            [
                round(
                    float(
                        np.mean(
                            [
                                r["squared"]
                                for r in predictions
                                if r["model"] == mode and (r["seed"] == SEED) == held
                            ]
                        )
                    ),
                    4,
                )
                for held in (False, True)
            ],
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
