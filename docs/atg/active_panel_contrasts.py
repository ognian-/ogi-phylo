"""Exploratory forecast tests on differences between the same two donors across clocks."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from active_panel_plan import CLOCKS, MODELS, SEED
from construct_panel_donors import seal
from frontier_actions import require, table
from memory_panel_grade import checkpoint
from reach_panel_runs import pin
from survive_predict import read_rows

DIFFERENCES = {
    "timing1": ("early1", "late1"),
    "timing5": ("early5", "late5"),
    "dose_early": ("early5", "early1"),
    "dose_late": ("late5", "late1"),
}


def contrasts(y):
    d = {k: y[a] - y[b] for k, (a, b) in DIFFERENCES.items()}
    return {**y, **d, "interaction": d["timing5"] - d["timing1"]}


def sign(x):
    return int(x > 1e-6) - int(x < -1e-6)


def classify(y, p, pair):
    if pair is None:
        return {}
    a, b = pair
    flip = sign(y[a]) * sign(y[b]) == -1
    predicted = sign(p[a]) * sign(p[b]) == -1
    hit = flip and predicted and sign(y[a]) == sign(p[a])
    return {"flips": int(flip), "predicted": int(predicted), "hits": int(hit)}


def summarize(key, rows):
    y = np.array([r["actual"] for r in rows])
    p = np.array([r["forecast"] for r in rows])
    excess = (p - y) ** 2 - y**2
    bootstrap = (
        np.random.default_rng(SEED).choice(excess, (5000, len(excess))).mean(axis=1)
    )
    lo, hi = np.percentile(bootstrap, [2.5, 97.5])
    result = {
        "target": key[0],
        "method": key[1],
        "contrast": key[2],
        "n": len(rows),
        "nonzero": int(np.count_nonzero(y)),
        "correct": sum(sign(r["actual"]) * sign(r["forecast"]) == 1 for r in rows),
        "wrong": sum(sign(r["actual"]) * sign(r["forecast"]) == -1 for r in rows),
        "mse": float(np.mean((p - y) ** 2)),
        "null_mse": float(np.mean(y**2)),
        "mse_excess": float(excess.mean()),
        "lo": float(lo),
        "hi": float(hi),
        "mean_abs_forecast": float(np.abs(p).mean()),
        "mean_abs_observed": float(np.abs(y).mean()),
    }
    if key[2] in DIFFERENCES:
        result.update(
            {k: sum(r[k] for r in rows) for k in ("flips", "predicted", "hits")}
        )
    return result


def compare(draw, history, predictions):
    paired = defaultdict(list)
    for r in draw:
        if int(r["sampled"]):
            paired[r["case"]].append(r["parent"])
    truth = {
        (r["case"], r["parent"], r["schedule"]): {
            **r,
            "cap64": checkpoint(r, 64_000_000)[0],
        }
        for r in history
    }
    preds = {
        (r["case"], r["parent"], r["schedule"], r["method"]): r for r in predictions
    }
    for c, arms in paired.items():
        if len(arms) < 2:
            continue
        a, b = arms
        for target in ("search2", "search4", "cap64"):
            y = contrasts(
                {
                    k: int(truth[c, b, k][target]) - int(truth[c, a, k][target])
                    for k in CLOCKS
                }
            )
            for method in MODELS:
                h = "search4" if target == "cap64" else target
                pred = contrasts(
                    {
                        k: float(preds[c, b, k, method][h])
                        - float(preds[c, a, k, method][h])
                        for k in CLOCKS
                    }
                )
                for k, v in y.items():
                    yield {
                        "case": c,
                        "first": a,
                        "second": b,
                        "target": target,
                        "method": method,
                        "contrast": k,
                        "actual": v,
                        "forecast": round(pred[k], 7),
                        **classify(y, pred, DIFFERENCES.get(k)),
                    }


def main(u, check):
    root = u / "panel"
    files = [
        root / "grade.json",
        root / "draw.tsv",
        root / "history.tsv",
        u / "temporal/predictions.tsv",
        Path(__file__),
    ]
    pin(files[0])
    rows = list(compare(*(read_rows(f) for f in files[1:4])))
    groups = defaultdict(list)
    for r in rows:
        groups[r["target"], r["method"], r["contrast"]].append(r)
    require(all(len(group) == 62 for group in groups.values()), "paired roster")
    for name, batch in (
        ("conditional", rows),
        ("contrasts", [summarize(k, v) for k, v in groups.items()]),
    ):
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
    seal(root / "contrasts.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
