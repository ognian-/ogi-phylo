"""Founder contrasts in realized, held strict NNI, and paid intervention samples."""

import argparse
from pathlib import Path

import numpy as np
from preserve_rights_open import verify_pins
from preserve_signal import MODELS, TARGETS, read_rows, require, table
from preserve_signal_stress import CHALLENGE

SCALARS = ("paths", "join", "count", "access", "kernel")


def quantities(rows, field):
    def value(r):
        if field == "count":
            return np.log1p(float(r["first"]) + float(r["next"]))
        if field in ("paths", "join"):
            return np.log1p(float(r[field]))
        return float(r[field])

    return np.array([value(b) - value(a) for a, b in rows])


def pairs(root, challenge, prior):
    label = "old" if prior else "fresh"
    fields = read_rows(root / ("train.tsv" if prior else "predictions.tsv"))
    actual = read_rows(
        root
        / (
            ("stress-old.tsv" if prior else "stress-labels.tsv")
            if challenge
            else label + "-actual.tsv"
        )
    )
    lookup = {(r["case"], r["arm"]): r for r in actual}
    extended = {}
    if challenge and not prior:
        extended = {
            (r["case"], r["arm"]): r for r in read_rows(root / "stress-predictions.tsv")
        }
    cases = []
    for a, b in zip(fields[::2], fields[1::2], strict=True):
        require(
            a["case"] == b["case"] and (a["arm"], b["arm"]) == ("thin", "broad"),
            "arm order",
        )

        def join(row):
            key = row["case"], row["arm"]
            return {
                **row,
                **lookup[key],
                **{"held_" + k: v for k, v in extended.get(key, {}).items()},
            }

        if challenge and not int(lookup[a["case"], "thin"]["offers"]):
            continue
        cases.append((join(a), join(b)))
    return cases


def grade(root, challenge):
    training = pairs(root, challenge, True)
    test = pairs(root, challenge, False)
    results = []
    for set_name, group in (
        ("ordered", test),
        ("bytes", [(a, b) for a, b in test if a["witness"] == b["witness"]]),
    ):
        for target in CHALLENGE if challenge else TARGETS:
            y = quantities(group, target)
            past = quantities(training, target)
            models = {"zero": np.zeros(len(y))}
            # OLS through the origin on historical contrasts. Used only for error,
            # alongside the preregistered heuristic ordering by raw magnitude.
            for name in SCALARS:
                train = quantities(training, name)
                beta = (past @ train) / max(1e-12, train @ train)
                models[name + "_ols"] = quantities(group, name) * beta
            for name in MODELS:
                if challenge:
                    models[name + "_stress"] = quantities(
                        group, "held_" + name + "_" + target
                    )
                    if target == "ties":
                        continue
                models[name] = quantities(group, name + "_" + target)
            for name, v in models.items():
                nonzero = np.abs(y) > 1e-8
                choice = np.sign(np.round(v, 8))
                hits = choice * np.sign(y) > 0
                abstain = choice == 0
                results.append(
                    {
                        "sample": set_name,
                        "target": target,
                        "model": name,
                        "n": len(y),
                        "positive": int(sum(y > 1e-8)),
                        "negative": int(sum(y < -1e-8)),
                        "nonzero": int(nonzero.sum()),
                        "abstain": int(sum(abstain & nonzero)),
                        "correct": int(sum(hits & nonzero)),
                        "mae": round(float(np.abs(v - y).mean()), 10),
                        "rmse": round(float(np.sqrt(((v - y) ** 2).mean())), 10),
                        "false_on_tie": int(sum((~abstain) & (~nonzero))),
                    }
                )
    return results


def run(root, stress, check):
    out = root / "signal"
    verify_pins(out / "lock.json")
    if stress:
        verify_pins(out / "stress-lock.json")
    graded = grade(out, stress)
    dst = out / ("stress-errors.tsv" if stress else "errors.tsv")
    table(dst, graded, check=check or dst.exists())
    for r in graded:
        if r["sample"] == "ordered" and r["target"] == "extra":
            print(
                r["model"],
                r["nonzero"],
                r["correct"],
                r["abstain"],
                r["rmse"],
                r["false_on_tie"],
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--stress", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.stress, args.check)
