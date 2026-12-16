"""Exploratory cross-panel transfer of proof tie breaks on older forecasts."""

import argparse
from dataclasses import replace
from pathlib import Path

import numpy as np

from frontier_actions import read, require, table
from next_policy_feedback import lookup, payload
from next_policy_grade import outcome, summarize
from phase_policy import ALL, CASES
from phase_policy_choice import decide, parse
from phase_policy_fit import ARCHIVE, LEDGER, design, history, predict
from survive_predict import read_rows


def crossfold(q, check):
    archive = q.parent / ARCHIVE
    x, y = history(archive)
    results, diagnostic = [], []
    for k, (sub, seed) in enumerate((("", 7719310), ("confirm", 7719311))):
        root = archive / sub
        folder = root / "policy"
        receipt = folder if k else folder / "quartet"
        cases = lookup(root / LEDGER)
        observed = lookup(root / "slots/native.tsv")
        menus = read(folder / "prefix.json")["rows"]
        with np.load(root / "paid/quartet/prices.npz") as v:
            inputs = design(root, seed, menus, v["quartet_path"])
        train = np.arange(len(y)) // 64 != k
        p, gain, rate = predict(x[train], y[train], inputs)
        baseline = {
            (row["case"], row["policy"]): row
            for row in read_rows(receipt / "allocations.tsv")
        }

        for i, case in enumerate(CASES):
            rows = [cases[case, a] for a in ALL]
            score = np.array(
                [
                    [
                        int(r[f])
                        for f in ("arrival", "search1", "search2", "search3", "search4")
                    ]
                    for r in rows
                ]
            )
            proof = np.array([bool(r["floor"]) for r in rows])
            signal = np.array(
                [int(observed[case, a]["slot_signal"]) for a in ALL], dtype=np.uint64
            )
            work = np.array([int(observed[case, a]["work"]) for a in ALL])
            sites = int(inputs[i, 0, 0, 0])
            file = receipt / "quartet_full-slot" / (case + ".model")
            panel = parse(file)
            require(
                file.with_suffix(".feedback").read_text()
                == payload(proof, signal, score),
                "feedback",
            )
            w = panel.weight / panel.weight.sum()
            excess = np.maximum(y[64 * k + i] - sites, 0)
            diagnostic.append(
                {
                    "seed": seed,
                    "case": case,
                    "available": int(proof.sum()),
                    "coverage_brier": float(np.mean((w @ rate[i] - proof) ** 2)),
                    "fitted_brier": float(np.mean((w @ p[i] - proof) ** 2)),
                    "excess_mse": float(np.mean((w @ gain[i] - excess) ** 2)),
                }
            )
            for tag, utility in (
                ("score", np.zeros_like(p[i])),
                ("rate", 100000 * rate[i]),
                ("probability", 100000 * p[i]),
                ("proof", 1000 * gain[i]),
            ):
                candidate = replace(panel, proof=np.rint(utility).astype(np.int64))
                for strategy in ("greedy2", "bellman2", "bellman3i"):
                    events, _ = decide(candidate, score, signal, proof, strategy)
                    ids = [e["action"] for e in events]
                    row = outcome(
                        case, f"{seed}-{tag}-{strategy}", ids, rows, work, events=events
                    )
                    row["excess"] = max(0, (row["lower"] or 0) - sites)
                    if tag == "score":
                        prior = baseline[case, "quartet_full-slot-" + strategy]
                        require(
                            prior["actions"] == row["actions"]
                            and int(prior["score"]) == row["score"],
                            "prior sequence",
                        )
                    results.append(row)
    data = {}
    for row in results:
        data.setdefault(row["policy"], []).append(row)
    for name, rows in (
        ("cost", results),
        ("comparison", [summarize(k, v) for k, v in data.items()]),
        ("predictions", diagnostic),
    ):
        file = q / "policy" / f"history-{name}.tsv"
        table(file, rows, check=check or file.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    crossfold(args.archive.resolve(), args.check)
