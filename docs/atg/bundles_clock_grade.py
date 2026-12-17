"""Reconcile future paid publications and grade forecasts separately from policy value."""

import argparse
import time
from itertools import combinations
from pathlib import Path

import numpy as np
from bundles_clock import group
from frontier_actions import digest, read, require, table
from survive_predict import read_rows


def inputs(r):
    root = r / "clock"
    for label in ("lock", "supplement"):
        for path, sha in read(root / f"{label}.json").items():
            require(digest(Path(path)) == sha, "changed lock")
    files = r / "panel"
    history = {(x["case"], x["arm"]): x for x in read_rows(files / "history.tsv")}
    calls = {
        (x["case"], x["arm"], x["segment"]): x for x in read_rows(files / "suffix.tsv")
    }
    joined = []
    for a in read_rows(root / "features.tsv"):
        c, t = a["case"], a["arm"]
        h = history[c, t]
        require(
            h["score2"] == a["score"] and h["work2"] == a["work"], "prefix mismatch"
        )
        b = {
            "case": c,
            "arm": t,
            "score": int(a["score"]),
            "bootstrap": int(a["bootstrap"]),
            "prefix": int(a["work"]),
        }
        for j in (4, 6, 8):
            b[f"gain{j}"] = b["score"] - int(h[f"score{j}"])
            b[f"work{j}"] = int(h[f"work{j}"]) - b["prefix"]
        cpu = wall = 0
        for segment, j in (("step2", 4), ("tail4", 8)):
            q = calls[c, t, segment]
            require(q["score"] == h[f"score{j}"], "publication mismatch")
            cpu += float(q["solve_cpu"]) + float(q["check_cpu"])
            wall += (int(q["solve_wall_ns"]) + int(q["check_wall_ns"])) / 1e9
            b[f"cpu{j}"] = cpu
            b[f"wall{j}"] = wall
        joined.append(b)
    require(len(joined) == len(history) == 256, "paid coverage")
    return joined


def interval(d):
    x = np.array(d)
    require(x.shape == (64,), "resample founders")
    idx = np.random.default_rng(7719321).integers(0, len(x), (5000, len(x)))
    lo, hi = np.percentile(x[idx].sum(1), [2.5, 97.5])
    return {
        "delta": float(x.sum()),
        "wins": int(sum(x > 0)),
        "losses": int(sum(x < 0)),
        "lo": float(lo),
        "hi": float(hi),
    }


def errors(y, z, name, target, scale=1):
    e = (z - y) / scale
    groups = e.reshape(-1, 4)
    return {
        "target": target,
        "method": name,
        "mean": float(y.mean() / scale),
        "forecast": float(z.mean() / scale),
        "mae": float(np.abs(e).mean()),
        "rmse": float(np.mean(e**2) ** 0.5),
        "centered_rmse": float(
            np.mean((groups - groups.mean(axis=1, keepdims=True)) ** 2) ** 0.5
        ),
        "bias": float(e.mean()),
    }


def brier(y, p, tag, k):
    require((p >= -1e-12).all() and (p <= 1 + 1e-12).all(), "invalid probability")
    p = np.clip(p, 0, 1)
    return {
        "target": tag,
        "limit": k,
        "rate": float(y.mean()),
        "forecast": float(p.mean()),
        "brier": float(np.mean((p - y) ** 2)),
    }


def assess(root, data, check):
    pred = read_rows(root / "predictions.tsv")
    prior = read(root / "prior.json")
    first = read_rows(root / "first.tsv")
    keys = lambda d: [(r["case"], r["arm"]) for r in d]
    require(
        keys(pred) == keys(data) == keys(first)
        and all(
            len(v) == 4 and len({i // 4 for i in v}) == 1 for v in group(data).values()
        ),
        "key drift",
    )

    def field(rows, key):
        return np.array([float(r[key]) for r in rows])

    losses = []
    calib = []
    for outcome, horizons in (
        ("gain", (4, 6, 8)),
        ("work", (4, 6, 8)),
        ("cpu", (4, 8)),
        ("wall", (4, 8)),
    ):
        for i, j in enumerate(horizons):
            name = outcome + str(j)
            scale = 1e6 if outcome == "work" else 1
            y = field(data, name)
            average = np.mean([r["labels"][outcome][i] for r in prior])
            losses.append(
                errors(y, np.full_like(y, average), "prior-mean", name, scale)
            )
            losses.append(errors(y, field(pred, name), "analog", name, scale))
            if outcome == "work":
                losses.append(
                    errors(
                        y,
                        field(data, "prefix") * int((j - 2) // 2),
                        "prefix-rate",
                        name,
                        scale,
                    )
                )
    terminal = field(data, "gain8")
    initial = field(data, "score")
    ranks = []
    for method in ("current", "latest", "dmd", "structural", "spectral", "gain8"):
        est = np.zeros(len(data)) if method == "current" else field(pred, method)
        if method != "gain8":
            losses.append(errors(terminal, est, method, "gain8"))
        z = initial - est
        truth = initial - terminal
        for c, idx in group(data).items():
            available = idx[1:]
            votes = []
            for a, b in combinations(available, 2):
                order = truth[b] - truth[a]
                if order:
                    q = order * (z[b] - z[a])
                    votes.append(1 if q > 0 else 0.5 if q == 0 else 0)
            k = min(available, key=lambda i, z=z: (z[i], initial[i], data[i]["arm"]))
            ranks.append(
                {
                    "case": c,
                    "method": method,
                    "parent": data[k]["arm"],
                    "accuracy": float(np.mean(votes)) if votes else "",
                    "regret": float(truth[k] - truth[available].min()),
                    "remaining": float(terminal[k]),
                }
            )
    for k in (16, 32, 64, 128, 256):
        mask = np.column_stack(
            [field(data, "work" + str(j)) <= k * 1e6 for j in (4, 6, 8)]
        )
        gains = np.column_stack([field(data, "gain" + str(j)) for j in (4, 6, 8)])
        affordable = (mask * gains).max(axis=1)
        if k < 256:
            calib.append(brier(mask[:, 0], field(pred, f"p4_{k}"), "pair4", k))
        calib.append(brier(affordable > 0, field(first, f"strict{k}"), "strict", k))
        losses.append(
            errors(affordable, field(first, f"save{k}"), "analog", f"affordable{k}")
        )
    for name, batch in (
        ("observed", data),
        ("errors", losses),
        ("ranking", ranks),
        ("publication", calib),
    ):
        table(root / f"{name}.tsv", batch, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    root = args.r.resolve()
    start = time.monotonic()
    while args.watch and not (root / "panel/history.tsv").is_file():
        require(time.monotonic() - start < 1800, "missing history")
        time.sleep(2)
    result = inputs(root)
    assess(root / "clock", result, args.check)
    print("graded", len(result))
