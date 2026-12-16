"""Fit signed admission proof shifts on archived 28-word crossed controls."""

import frontier_trials as ft
import numpy as np
from construct_spectral_graph import MODELS, Landscape
from directed_geometry import check
from frontier_actions import digest
from phase_tie_repair import snapshot
from survive_predict import read_rows

CAPS = (3, 12, 48)
HIST = "atg-directed.LnrCh2No"


def features(cost, offers, common):
    # Direct graph statistics stay available to every arm. One scalar changes.
    return {
        method: np.array([cost, *common, offers[method][0]], dtype=float)
        for method in MODELS
    }


def history(root):
    prices = {}
    files = {}
    log = root / "crossed/summary.tsv"
    files[str(log)] = digest(log)
    for r in read_rows(log):
        if r["source"] == r["witness"]:
            prices.setdefault((r["uid"], r["action"]), {})[
                int(r["cap"]), int(r["source"])
            ] = int(r["lower"])
    samples = []
    nulls = 0
    for (uid, name), values in prices.items():
        seed, case, _ = uid.split("/")
        folder = root / ("ties" if seed == "7719312" else f"ties-{seed}") / case / name
        l = Landscape(ft.data(f"literal-{seed}/{case}"))
        pair = []
        for m in ("ordered", "lookahead"):
            source = folder / m / "proposal.pb"
            files[str(source)] = digest(source)
            shape, _, total = snapshot(source)
            check(l.score(shape) == total, "archived donor mismatch")
            pair.append(features(total, *l.features(shape)))
        x = {name: pair[1][name] - pair[0][name] for name in MODELS}
        y = np.array([values[k, 1] - values[k, 0] for k in CAPS])
        samples.append((uid.rsplit("/", 1)[0], x, y))
    for directory in ("ties-7719310", "ties-7719311", "ties"):
        log = root / directory / "admissions.tsv"
        files[str(log)] = digest(log)
        for r in read_rows(log):
            check(
                r["actual"] == r["ordered"] and r["low"] == r["lookahead"],
                "nonzero historical admission residual",
            )
            nulls += 2
    check(len(samples) == 28 and nulls == 592, "historical coverage")
    return samples, files


def fit(rows):
    # Equal weight per founder, zero intercept for antisymmetric contrasts.
    ids = [row[0] for row in rows]
    w = np.array([1 / ids.count(i) for i in ids])
    w /= w.sum()
    y = np.array([r[2] for r in rows])
    beta = {}
    for method in MODELS:
        x = np.stack([r[1][method] for r in rows])
        rms = np.sqrt(w @ (x * x))
        scale = np.divide(1, rms, out=np.zeros_like(rms), where=rms > 1e-10)
        z = x * scale
        lhs = z.T @ (w[:, None] * z) + np.eye(x.shape[1])
        beta[method] = np.round(
            scale[:, None] * np.linalg.solve(lhs, z.T @ (w[:, None] * y)), 12
        )
    return beta


def holdout(samples):
    metrics = []
    for seed in ("7719310", "7719311", "7719312"):
        train = [r for r in samples if not r[0].startswith(seed)]
        test = [r for r in samples if r[0].startswith(seed)]
        beta = fit(train)
        for m in ("zero", *MODELS):
            e = np.stack([y if m == "zero" else y - x[m] @ beta[m] for _, x, y in test])
            metrics.append(
                {
                    "seed": seed,
                    "model": m,
                    "words": len(test),
                    **{
                        f"mse_{k}": round(float(v), 10)
                        for k, v in zip(CAPS, (e * e).mean(0), strict=True)
                    },
                }
            )
    return metrics
