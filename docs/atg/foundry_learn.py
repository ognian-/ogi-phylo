"""Exploratory cross-fitted dispatch from observed common prefixes."""

import argparse
from pathlib import Path
from time import process_time

import numpy as np
from construct_panel_donors import seal
from frontier_actions import ledger, require, table
from survive_predict import read_rows

PAIRED = ("early5", "adaptive")
OPENINGS = (*PAIRED, "early1", "late5")
ADMISSIONS = (
    "path-first",
    "early1",
    "ordinary",
    "refine",
    "greedy",
    "diversity",
    "compensation",
    "minimax",
    "direct",
    "spectral",
    "adaptive",
)
FEATURES = (
    "input_TOTAL",
    "work",
    "publication_work",
    "offers",
    "inspected",
    "eligible",
    "repair_quotes",
    "repair_duplicates",
    "repair_seeds",
    "repair_resolved",
    "repair_strict",
    "path_nominated",
    "path_joins",
)
SEED = 7719320


def crossfit(x, y, folds, method):
    """Predict action contrasts on complete held founders. No held centering."""
    if len(x) != len(y) or len(x) != len(folds) or len(set(folds)) < 2:
        raise ValueError("invalid grouping")
    output = np.zeros_like(y, dtype=float)
    for k in sorted(set(folds)):
        train = folds != k
        test = ~train
        z = x[train]
        scales = z.std(0)
        t = np.clip((x - z.mean(0)) / np.where(scales < 1e-10, 1, scales), -4, 4)
        rhs = y[train] - y[train].mean(axis=1, keepdims=True)
        mean = rhs.mean(axis=0)
        if method == "mean":
            output[test] = mean
            continue
        gram = t @ t.T
        kernel = gram / t.shape[1]
        if method == "pairs":
            d = t.shape[1]
            kernel += (gram**2 - (t * t) @ (t * t).T) / (d * (d - 1))
        elif method != "linear":
            raise ValueError(method)
        fit = np.linalg.solve(
            kernel[train][:, train] + np.eye(sum(train)) * 4, rhs - mean
        )
        output[test] = mean + kernel[test][:, train] @ fit
    return output


def transitions(folder, case):
    packet = []
    for arm in PAIRED:
        path = folder / case / arm / "0/run/search-000000"
        first, second = [r for r in ledger(path) if r["event"] == "enrichment-job"]
        require(first["kind"] == "paths", "no common probe")
        packet.append([first[k] for k in FEATURES] + [second["input_TOTAL"]])
    # The second producer's input is the settled cost after the first.
    require(packet[0] == packet[1], "first producer differed before choice")
    return packet[0]


def fit(q, mode, check):
    root = q / "schedule/fresh"
    games = root / "cases.tsv"
    files = [Path(__file__), games, root / "grade.json"]
    records = {(r["case"], r["arm"]): r for r in read_rows(games)}
    cases = sorted({k for k, _ in records})
    require(len(cases) == 64, "incomplete fresh setup")
    names = OPENINGS
    targets = ("saved4", "saved8", "save64", "area64")
    if mode == "response":
        names = PAIRED
        data = [transitions(root, case) for case in cases]
    elif mode == "opening":
        # These initial chart statistics are available before buying a visit.
        first = [
            r
            for r in read_rows(root / "stages.tsv")
            if r["arm"] == "early5" and r["job"] == "0"
        ]
        require([r["case"] for r in first] == cases, "initial stage order")
        data = [
            [float(r[k]) for k in ("total", "cost", "nodes", "edges")] for r in first
        ]
    else:
        names = ADMISSIONS
        targets = ("score4", "score", "score64", "funded64")
        files.extend(
            [
                q / "panel/results.tsv",
                q / "policy/features.tsv",
                q / "time/decisions.tsv",
            ]
        )
        records = {(r["case"], r["arm"]): r for r in read_rows(files[-3])}
        features = {(r["case"], r["parent"]): r for r in read_rows(files[-2])}
        predictions = {
            (r["case"], r["method"]): r
            for r in read_rows(files[-1])
            if r["schedule"] == "early5"
        }
        data = []
        for case in cases:
            row = [float(records[case, names[0]]["start"])]
            for p in ("p000", "p001", "p002", "p003"):
                row.extend(
                    float(features[case, p][k])
                    for k in (
                        "price_at_admission",
                        "worst",
                        "sum_regret",
                        "support",
                        "whole_ties",
                        "gap_change",
                    )
                )
            for k in ("direct", "spectral", "hybrid"):
                row.extend(
                    float(predictions[case, k][j])
                    for j in ("gain", "protect", "p_reply", "p_paid", "p_win")
                )
            data.append(row)
    x = np.array(data, dtype=float)
    folds = np.random.default_rng(SEED).permutation(len(x)) % 8
    totals = []
    choices = []
    t = process_time()
    for target in targets:
        y = np.array([[float(records[c, n][target]) for n in names] for c in cases])
        if mode == "preserve":
            y = (
                np.array([float(records[c, names[0]]["start"]) for c in cases])[:, None]
                - y
            )
        for model in ("mean", "linear", "pairs"):
            pred = crossfit(x, y, folds, model)
            chosen = pred.argmax(1)
            truth = y[np.arange(len(y)), chosen]
            delta = truth - y[:, 0]
            counts = np.bincount(chosen, minlength=len(names))
            totals.append(
                {
                    "target": target,
                    "model": model,
                    "base": y[:, 0].sum(),
                    "best_fixed": y.sum(0).max(),
                    "selected": truth.sum(),
                    "oracle": y.max(1).sum(),
                    "wins": sum(delta > 0),
                    "ties": sum(delta == 0),
                    "losses": sum(delta < 0),
                    "allocation": " ".join(
                        n + "=" + str(c)
                        for n, c in zip(names, counts, strict=True)
                        if c
                    ),
                }
            )
            for i, c in enumerate(cases):
                choices.append(
                    {
                        "case": c,
                        "fold": folds[i],
                        "model": model,
                        "target": target,
                        "chosen": names[chosen[i]],
                        "delta": delta[i],
                        **{n: f"{p:.8f}" for n, p in zip(names, pred[i], strict=True)},
                    }
                )
    print(mode, process_time() - t)
    for suffix, batch in (("totals", totals), ("decisions", choices)):
        p = root / (mode + "-" + suffix + ".tsv")
        table(p, batch, check=check or p.exists())
        files.append(p)
    seal(root / (mode + ".json"), files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("mode", choices=("opening", "response", "preserve"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    fit(args.archive.resolve(), args.mode, args.check)
